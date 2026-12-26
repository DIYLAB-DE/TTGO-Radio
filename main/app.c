// Copyright (C) 2026 DIYLAB-DE
// This file is part of TTGO-Radio, licensed under the GNU General Public License version 3, see LICENSE. Additional permissions under section 7 apply, see ADDITIONAL-PERMISSION.md.

#include <stdarg.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include "driver/gpio.h"
#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include "I18n.h"
#include "app.h"
#include "board.h"
#include "bt_audio.h"
#include "gfx.h"
#include "lcd.h"
#include "net.h"
#include "radio.h"
#include "settings.h"
#include "ui_draw.h"

static const char *TAG = "app";

typedef struct
{
    app_event_t ev;
    int arg;
} msg_t;

typedef enum
{
    V_MAIN,
    V_VOLUME,
    V_MENU,
    V_BTSCAN,
    V_BTLIST,
    V_SETUP,
    V_INFO,
    V_TEST
} view_t;

// Times in ms
#define HOLD_MS         550
#define REPEAT_MS       170
#define SWITCH_DELAY_MS 700  ///< avoids starting every station while stepping through the list
#define SAVE_DELAY_MS   3000 ///< spares the flash
#define VOLUME_VIEW_MS  1800
#define MENU_VIEW_MS    20000
#define PLAY_SETTLE_MS  1000 ///< the audio channel must have been open for this long before playback starts
#define SHOT_WAIT_MS    1000 ///< the web server waits this long for the controller
#define SHOT_IDLE_MS    2000 ///< screenshot: longest pause between two blocks
#define SHOT_MAX_MS     6000 ///< screenshot: longest total duration

#define VU_MS    50 ///< interval between two frames of the level meter
#define VU_DELAY 4  ///< the level is displayed this many frames after it was decoded: 200 ms, roughly the time the audio takes to reach the speaker
#define VU_FALL  2  ///< the level drops by one segment after this many frames: 2 dB per 100 ms

#define WIFI_LEVELS    4 ///< number of signal strength levels
#define WIFI_MARGIN_DB 3 ///< the signal must fall this far below the threshold of a level before the display goes back

static QueueHandle_t s_q;
static RTC_SLOW_ATTR ui_model_t s_m; ///< in RTC memory, where one access takes about 0.7 µs
static view_t s_view = V_MAIN;
static bool s_force = true;
static int64_t s_view_until;

static int s_station, s_volume;
static bool s_flip;
static bool s_want_play = true;
static bool s_radio_on;
static bool s_switch;
static bool s_new_url; ///< the selected station has a new address, the radio still uses the old one
static int64_t s_switch_at, s_save_at;
static bool s_test_sink;
static uint8_t s_wifi_level = 1; ///< signal strength from 1 to WIFI_LEVELS

static int s_menu_sel;
static RTC_SLOW_ATTR bt_dev_t s_devs[BT_SCAN_MAX];
static int s_ndevs;
static int64_t s_setup_done_at;

static SemaphoreHandle_t s_list_done; ///< the controller has switched to the new station list

static SemaphoreHandle_t s_shot_done;
static _Atomic(uint16_t *) s_shot_px; ///< destination of the requested block, NULL without a pending request
static int s_shot_block;
static bool s_shot_ok;     ///< result of the last request
static bool s_shot_active; ///< capture in progress, the display is frozen
static int64_t s_shot_next_by, s_shot_end_by;

static int64_t now_ms(void)
{
    return esp_timer_get_time() / 1000;
}

int app_station(void)
{
    return s_station;
}

int app_volume(void)
{
    return s_volume;
}

bool app_want_play(void)
{
    return s_want_play;
}

bool app_test_sink(void)
{
    return s_test_sink;
}

void app_post(app_event_t ev, int arg)
{
    msg_t m = { ev, arg };
    if (s_q)
        xQueueSend(s_q, &m, 0);
}

void app_stations_saved(void)
{
    msg_t m = { EV_STATIONS_CHANGED, 0 };
    // The web server is already running before the controller starts
    while (!s_q)
        vTaskDelay(pdMS_TO_TICKS(10));
    xQueueSend(s_q, &m, portMAX_DELAY);
    xSemaphoreTake(s_list_done, portMAX_DELAY);
}

// ===================================================================
// Screenshot
// ===================================================================

bool app_screenshot_read(int block, uint16_t *px)
{
    if (!s_shot_done)
        return false; // the controller is not running yet
    xSemaphoreTake(s_shot_done, 0);
    s_shot_block = block;
    atomic_store(&s_shot_px, px);
    app_post(EV_SHOT_READ, 0);
    if (xSemaphoreTake(s_shot_done, pdMS_TO_TICKS(SHOT_WAIT_MS)) != pdTRUE)
    {
        // Withdrawn before the controller has started: px is no longer written to
        if (atomic_exchange(&s_shot_px, NULL))
            return false;
        // The block is being filled right now, that only takes a few more milliseconds
        xSemaphoreTake(s_shot_done, portMAX_DELAY);
    }
    return s_shot_ok;
}

void app_screenshot_end(void)
{
    app_post(EV_SHOT_END, 0);
}

// Counterpart of app_screenshot_read() in the controller task.
static void read_shot_block(void)
{
    uint16_t *px = atomic_exchange(&s_shot_px, NULL);
    if (!px)
        return;
    if (s_shot_block == 0)
    {
        s_shot_active = true;
        s_shot_end_by = now_ms() + SHOT_MAX_MS;
    }
    int y = LCD_HEIGHT - 1 - s_shot_block * APP_SHOT_ROWS;
    s_shot_ok = s_shot_active;
    for (int i = 0; s_shot_ok && i < APP_SHOT_ROWS; i++)
        s_shot_ok = lcd_read_row(y - i, px + i * LCD_WIDTH);
    s_shot_next_by = now_ms() + SHOT_IDLE_MS;
    if (!s_shot_ok || y < APP_SHOT_ROWS)
        s_shot_active = false;
    xSemaphoreGive(s_shot_done);
}

// ===================================================================
// Actions
// ===================================================================

static void set_view(view_t v, int timeout_ms)
{
    s_view = v;
    s_view_until = timeout_ms ? now_ms() + timeout_ms : 0;
}

// Next, previous and the count on the display cover only the favourites if that is selected and there are any.
static bool favs_only(void)
{
    return settings_fav_only() && stations_favourites() > 0;
}

static void set_station(int slot)
{
    s_station = slot;
    s_switch = true;
    s_switch_at = now_ms() + SWITCH_DELAY_MS;
    s_save_at = now_ms() + SAVE_DELAY_MS;
    s_want_play = true;
}

static void step_station(int dir)
{
    set_station(stations_step(s_station, dir, favs_only()));
}

// Starts the selected station with its new address as soon as the radio gets no audio from the old one. Rebuffering is part of the current playback.
static void adopt_new_url(void)
{
    if (!s_new_url || !s_radio_on || s_switch)
        return;
    radio_status_t st;
    radio_get_status(&st);
    if (st.state == RADIO_STATE_ERROR || st.state == RADIO_STATE_CONNECTING)
    {
        s_switch = true;
        s_switch_at = now_ms();
    }
}

// Switches to the newly saved station list. Playback continues as long as the selected station still exists.
static void change_stations(void)
{
    station_change_t change;
    s_station = stations_activate(s_station, &change);
    settings_set_station(s_station);
    if (change == STATION_GONE)
    {
        s_switch = true;
        s_switch_at = now_ms();
    }
    else if (change == STATION_NEW_URL)
    {
        s_new_url = true;
        adopt_new_url();
    }
    xSemaphoreGive(s_list_done);
}

// Sets the step on the Bluetooth device and in the radio. If the device controls the volume, the audio goes over the Bluetooth link at full level, only step 0 is muted in the radio as well.
static void apply_volume(void)
{
    bt_audio_set_volume(s_volume);
    if (bt_audio_volume_remote())
        radio_set_volume(s_volume ? VOLUME_MAX : 0);
    else
        radio_set_volume(s_volume);
}

static void set_volume(int v)
{
    if (v < 0)
        v = 0;
    if (v > VOLUME_MAX)
        v = VOLUME_MAX;
    s_volume = v;
    apply_volume();
    s_save_at = now_ms() + SAVE_DELAY_MS;
}

// Adopts a volume changed on the Bluetooth device, and the change between volume control in the radio and on the device.
static void sync_bt_volume(void)
{
    int v = bt_audio_volume_take();
    if (v >= 0 && v != s_volume)
    {
        ESP_LOGI(TAG, "Lautstärke am Bluetooth-Gerät verstellt: Stufe %d", v);
        s_volume = v;
        s_save_at = now_ms() + SAVE_DELAY_MS;
    }
    apply_volume();
}

static void set_language(const char *code)
{
    I18n_setLanguage(code);
    settings_set_ui_language(I18n_languageCode());
}

static void set_flip(bool flip)
{
    s_flip = flip;
    settings_set_flip(flip);
    lcd_set_flip(flip);
    s_shot_active = false; // the remaining rows would come from the new position
    s_force = true;
}

static void set_brightness(int percent)
{
    settings_set_brightness(percent);
    lcd_backlight(settings_brightness());
}

// Starts or stops the stream depending on Wi-Fi, Bluetooth and whether playback is wanted.
static void apply_playback(void)
{
    bool sink = s_test_sink || bt_audio_state() >= BT_CONNECTED;
    // Right after the audio channel opens, the Bluetooth link is congested and the stack fills the memory with waiting audio packets. The decoder needs 31 KB when it starts and is therefore only allocated afterwards.
    bool settled = s_test_sink || s_radio_on || bt_audio_streaming_ms() >= PLAY_SETTLE_MS;
    bool can = s_want_play && sink && settled && net_state() == NET_CONNECTED;
    if (can && (!s_radio_on || (s_switch && now_ms() >= s_switch_at)))
    {
        static RTC_SLOW_ATTR char url[STATION_URL_MAX];
        if (stations_get(s_station, NULL, 0, url, sizeof url))
        {
            radio_play(url);
            s_radio_on = true;
            s_new_url = false;
        }
        s_switch = false;
    }
    else if (!can && s_radio_on)
    {
        radio_stop();
        s_radio_on = false;
    }
}

// ===================================================================
// Menu
// ===================================================================

enum
{
    M_PLAY,
    M_FAV,
    M_BT,
    M_WIFI,
    M_FLIP,
    M_LANG,
    M_INFO,
    M_BACK,
    M_COUNT
};

static void open_menu(void)
{
    s_menu_sel = 0;
    set_view(V_MENU, MENU_VIEW_MS);
}

static void start_bt_scan(void)
{
    bt_audio_scan_start();
    set_view(V_BTSCAN, 0);
}

static void start_setup(void)
{
    if (net_state() != NET_AP)
        net_start_ap();
    s_setup_done_at = 0;
    set_view(V_SETUP, 0);
}

static void stop_setup(void)
{
    net_stop_ap();
    set_view(V_MAIN, 0);
}

static void menu_activate(void)
{
    if (s_view == V_MENU)
    {
        switch (s_menu_sel)
        {
        case M_PLAY:
            s_want_play = !s_want_play;
            set_view(V_MAIN, 0);
            break;
        case M_FAV: settings_set_fav_only(!settings_fav_only()); break;
        case M_BT: start_bt_scan(); break;
        case M_WIFI: start_setup(); break;
        case M_FLIP: set_flip(!s_flip); break;
        case M_LANG: set_language(I18n_currentLang() == LANG_DE ? "en" : "de"); break;
        case M_INFO: set_view(V_INFO, MENU_VIEW_MS); break;
        default: set_view(V_MAIN, 0); break;
        }
    }
    else if (s_view == V_BTLIST)
    {
        if (s_menu_sel < s_ndevs)
        {
            bt_audio_select(&s_devs[s_menu_sel]);
            set_view(V_MAIN, 0);
        }
        else if (s_menu_sel == s_ndevs)
        {
            start_bt_scan();
        }
        else
        {
            set_view(V_MAIN, 0);
        }
    }
}

// ===================================================================
// Buttons
// ===================================================================

// Returns true if holding the button any longer is to repeat the action (volume only).
static bool on_button(int b)
{
    bool top = (b == BTN_TOP_SHORT || b == BTN_TOP_HOLD);
    bool hold = (b == BTN_TOP_HOLD || b == BTN_BOTTOM_HOLD);

    if (b == BTN_BOTH)
    {
        if (s_view == V_MAIN || s_view == V_VOLUME || s_view == V_SETUP)
            open_menu();
        else
            set_view(V_MAIN, 0);
        return false;
    }
    switch (s_view)
    {
    case V_MAIN:
        if (hold)
        {
            set_volume(s_volume + (top ? 1 : -1));
            set_view(V_VOLUME, VOLUME_VIEW_MS);
            return true;
        }
        step_station(top ? 1 : -1);
        break;
    case V_VOLUME:
        set_volume(s_volume + (top ? 1 : -1));
        set_view(V_VOLUME, VOLUME_VIEW_MS);
        return true;
    case V_MENU:
    case V_BTLIST:
    {
        int count = (s_view == V_MENU) ? M_COUNT : s_ndevs + 2;
        if (hold)
        {
            set_view(V_MAIN, 0);
        }
        else if (top)
        {
            menu_activate();
        }
        else
        {
            s_menu_sel = (s_menu_sel + 1) % count;
            s_view_until = now_ms() + MENU_VIEW_MS;
        }
        break;
    }
    case V_SETUP:
        // without credentials there is no way back
        if (!top && net_has_credentials())
            stop_setup();
        break;
    default:
        s_force = (s_view == V_TEST);
        set_view(V_MAIN, 0);
        break;
    }
    return false;
}

typedef struct
{
    int pin;
    uint8_t hist;
    uint8_t state; ///< 0 released, 1 pressed, 2 held, 3 used up (both pressed, or a hold that does not repeat)
    int64_t t_down, t_rep;
} btn_t;

static btn_t s_btn[2] = { { .pin = PIN_BTN_GPIO35 }, { .pin = PIN_BTN_GPIO0 } };

// Which button is on top? Depends on which way up the picture is.
static bool is_top(int i)
{
    return s_flip ? (i == 1) : (i == 0);
}

static void poll_buttons(void)
{
    int64_t now = now_ms();
    for (int i = 0; i < 2; i++)
    {
        btn_t *b = &s_btn[i], *o = &s_btn[1 - i];
        b->hist = (uint8_t)((b->hist << 1) | (gpio_get_level(b->pin) == 0));
        bool pressed = (b->hist & 7) == 7, released = (b->hist & 7) == 0;
        if (b->state == 0 && pressed)
        {
            b->state = 1;
            b->t_down = now;
            if (o->state == 1 || o->state == 2)
            {
                b->state = o->state = 3;
                on_button(BTN_BOTH);
            }
        }
        else if (b->state == 1 && released)
        {
            b->state = 0;
            on_button(is_top(i) ? BTN_TOP_SHORT : BTN_BOTTOM_SHORT);
        }
        else if (b->state == 1 && now - b->t_down >= HOLD_MS)
        {
            b->t_rep = now;
            b->state = on_button(is_top(i) ? BTN_TOP_HOLD : BTN_BOTTOM_HOLD) ? 2 : 3;
        }
        else if (b->state == 2 && released)
        {
            b->state = 0;
        }
        else if (b->state == 2 && now - b->t_rep >= REPEAT_MS)
        {
            b->t_rep = now;
            if (!on_button(is_top(i) ? BTN_TOP_HOLD : BTN_BOTTOM_HOLD))
                b->state = 3;
        }
        else if (b->state == 3 && released)
        {
            b->state = 0;
        }
    }
}

// ===================================================================
// Events
// ===================================================================

static void handle(const msg_t *m)
{
    switch (m->ev)
    {
    case EV_NEXT: step_station(1); break;
    case EV_PREV: step_station(-1); break;
    case EV_PLAY_INDEX:
        if (stations_get(m->arg, NULL, 0, NULL, 0))
        {
            set_station(m->arg);
            s_switch_at = now_ms();
        }
        break;
    case EV_PLAY: s_want_play = true; break;
    case EV_STOP: s_want_play = false; break;
    case EV_TOGGLE: s_want_play = !s_want_play; break;
    case EV_VOLUME: set_volume(m->arg); break;
    case EV_FLIP: set_flip(!s_flip); break;
    case EV_BRIGHTNESS: set_brightness(m->arg); break;
    case EV_FAV_ONLY: settings_set_fav_only(m->arg != 0); break;
    case EV_LANGUAGE: set_language(m->arg ? "en" : "de"); break;
    case EV_SETUP_START: start_setup(); break;
    case EV_SETUP_STOP: stop_setup(); break;
    case EV_BT_SCAN: start_bt_scan(); break;
    case EV_BT_SELECT:
    {
        bt_dev_t d[BT_SCAN_MAX];
        int n = bt_audio_scan_results(d, BT_SCAN_MAX);
        if (m->arg >= 0 && m->arg < n)
        {
            bt_audio_select(&d[m->arg]);
            if (s_view == V_BTSCAN || s_view == V_BTLIST)
                set_view(V_MAIN, 0);
        }
        break;
    }
    case EV_BT_FORGET: bt_audio_forget(); break;
    case EV_BT_VOLUME: sync_bt_volume(); break;
    case EV_STATIONS_CHANGED: change_stations(); break;
    case EV_BUTTON: on_button(m->arg); break;
    case EV_LCD_TEST:
        set_view(V_TEST, 0);
        s_force = true;
        break;
    case EV_TEST_SINK: s_test_sink = m->arg != 0; break;
    case EV_SHOT_READ: read_shot_block(); break;
    case EV_SHOT_END: s_shot_active = false; break;
    case EV_RESTART:
        settings_set_volume(s_volume);
        settings_set_station(s_station);
        vTaskDelay(pdMS_TO_TICKS(300));
        esp_restart();
        break;
    default:
        break;
    }
}

// ===================================================================
// Display
// ===================================================================

static void msg_line(int i, uint8_t style, const char *fmt, ...) __attribute__((format(printf, 3, 4)));

static void msg_line(int i, uint8_t style, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(s_m.msg[i], sizeof s_m.msg[i], fmt, ap);
    va_end(ap);
    s_m.msg_style[i] = style;
}

static void clear_msg(const char *title)
{
    snprintf(s_m.msg_title, sizeof s_m.msg_title, "%s", title);
    for (int i = 0; i < UI_MSG_LINES; i++)
    {
        s_m.msg[i][0] = 0;
        s_m.msg_style[i] = MSG_SMALL;
    }
}

static void build_main(void)
{
    radio_status_t st;
    radio_get_status(&st);
    net_state_t net = net_state();
    bt_state_t bt = bt_audio_state();

    bool favs = favs_only();
    s_m.st_index = stations_position(s_station, favs);
    s_m.st_count = favs ? stations_favourites() : stations_count();
    if (!stations_short(s_station, s_m.st_name, sizeof s_m.st_name))
        s_m.st_name[0] = 0;
    snprintf(s_m.title, sizeof s_m.title, "%s", st.title[0] ? st.title : st.name);
    s_m.play = UI_PLAY_STOPPED;

    bool sink = s_test_sink || bt >= BT_CONNECTED;
    const char *foot = "";
    if (net == NET_OFF)
    {
        foot = STR(RADIO_NO_WIFI);
    }
    else if (net == NET_AP)
    {
        foot = STR(RADIO_SETUP_RUNNING);
    }
    else if (net != NET_CONNECTED)
    {
        foot = STR(RADIO_WIFI_CONNECTING);
        s_m.play = UI_PLAY_CONNECTING;
    }
    else if (!sink && bt == BT_NO_DEVICE)
    {
        foot = STR(RADIO_NO_BT_CHOSEN);
    }
    else if (!sink)
    {
        STRF(s_m.foot, RADIO_WAITING_FOR, bt_audio_peer_name());
        foot = NULL;
        s_m.play = UI_PLAY_CONNECTING;
    }
    else if (!s_want_play)
    {
        foot = STR(RADIO_PAUSED);
    }
    else
    {
        switch (st.state)
        {
        case RADIO_STATE_PLAYING:
            s_m.play = UI_PLAY_PLAYING;
            if (st.bitrate_kbps > 0)
            {
                STRF(s_m.foot, RADIO_BITRATE, st.bitrate_kbps);
                foot = NULL;
            }
            else
            {
                foot = "MP3";
            }
            break;
        case RADIO_STATE_BUFFERING:
            s_m.play = UI_PLAY_BUFFERING;
            foot = STR(RADIO_LOADING);
            break;
        case RADIO_STATE_ERROR:
            s_m.play = UI_PLAY_ERROR;
            STRF(s_m.foot, COMMON_ERROR);
            if (st.error[0])
                snprintf(s_m.foot, sizeof s_m.foot, "%s", st.error);
            foot = NULL;
            break;
        default:
            s_m.play = UI_PLAY_CONNECTING;
            foot = STR(RADIO_CONNECTING);
            break;
        }
    }
    if (foot)
        snprintf(s_m.foot, sizeof s_m.foot, "%s", foot);
    if (s_m.play != UI_PLAY_PLAYING && s_m.play != UI_PLAY_BUFFERING)
        s_m.title[0] = 0;
}

static void menu_item(int i, unsigned key)
{
    snprintf(s_m.menu_items[i], sizeof s_m.menu_items[i], "%s", STR(key));
}

// Signal strength level for a measured value, level is the one displayed so far.
static uint8_t wifi_level(int rssi, uint8_t level)
{
    static const int8_t MIN_DBM[WIFI_LEVELS - 1] = { -78, -67, -55 }; // thresholds of levels 2 to 4
    uint8_t n = 1;
    while (n < WIFI_LEVELS && rssi >= MIN_DBM[n - 1] - (n < level ? WIFI_MARGIN_DB : 0))
        n++;
    return n;
}

// Number of segments for a peak value: the first one lights up from -48 dBFS, every 2 dB add another.
static uint8_t vu_level(uint16_t peak)
{
    static const uint16_t MIN_PEAK[UI_VU_STEPS] = { 130, 164, 207, 260, 328, 413, 519, 654, 823, 1036, 1305, 1642,
                                                    2068, 2603, 3277, 4125, 5193, 6538, 8231, 10362, 13045, 16423, 20675, 26029 };
    uint8_t n = 0;
    while (n < UI_VU_STEPS && peak >= MIN_PEAK[n])
        n++;
    return n;
}

// Advances the level meter by one frame. The level rises at once and falls slowly.
static void step_vu(void)
{
    static uint8_t wait[VU_DELAY][2]; ///< levels whose audio is still on its way to the speaker
    static uint8_t held[2];           ///< frames since the last rise or fall
    static int pos;
    uint16_t peak[2];
    radio_take_peaks(peak);
    for (int ch = 0; ch < 2; ch++)
    {
        uint8_t level = wait[pos][ch];
        wait[pos][ch] = s_volume > 0 ? vu_level(peak[ch]) : 0;
        if (level >= s_m.vu[ch])
        {
            s_m.vu[ch] = level;
            held[ch] = 0;
        }
        else if (++held[ch] >= VU_FALL)
        {
            s_m.vu[ch]--;
            held[ch] = 0;
        }
    }
    pos = (pos + 1) % VU_DELAY;
}

static void build_model(void)
{
    net_state_t net = net_state();
    bt_state_t bt = bt_audio_state();

    s_m.flip = s_flip;
    s_m.wifi = net == NET_CONNECTED ? UI_WIFI_OK : net == NET_CONNECTING ? UI_WIFI_CONNECTING
                                               : net == NET_AP           ? UI_WIFI_AP
                                                                         : UI_WIFI_OFF;
    s_m.wifi_level = s_wifi_level;
    s_m.bt = bt >= BT_CONNECTED ? UI_BT_OK : bt == BT_NO_DEVICE ? UI_BT_NONE
                                                                : UI_BT_SEARCHING;
    snprintf(s_m.bt_name, sizeof s_m.bt_name, "%s", bt_audio_peer_name());
    s_m.volume = (uint8_t)s_volume;
    s_m.volume_max = VOLUME_MAX;

    s_m.hint_menu = (s_view == V_MAIN || s_view == V_SETUP);
    switch (s_view)
    {
    case V_MAIN:
        s_m.screen = SCR_MAIN;
        s_m.hint_top = HINT_UP;
        s_m.hint_bottom = HINT_DOWN;
        build_main();
        break;
    case V_VOLUME:
        s_m.screen = SCR_VOLUME;
        s_m.hint_top = HINT_PLUS;
        s_m.hint_bottom = HINT_MINUS;
        break;
    case V_MENU:
        s_m.screen = SCR_MENU;
        s_m.hint_top = HINT_OK;
        s_m.hint_bottom = HINT_DOWN;
        STRF(s_m.menu_title, MENU_TITLE);
        menu_item(M_PLAY, s_want_play ? MENU_STOP : MENU_START);
        menu_item(M_FAV, settings_fav_only() ? MENU_STATIONS_FAV : MENU_STATIONS_ALL);
        menu_item(M_BT, MENU_BT_SEARCH);
        menu_item(M_WIFI, MENU_WIFI);
        menu_item(M_FLIP, MENU_FLIP);
        menu_item(M_LANG, MENU_LANGUAGE);
        menu_item(M_INFO, COMMON_INFO);
        menu_item(M_BACK, COMMON_BACK);
        s_m.menu_count = M_COUNT;
        s_m.menu_sel = s_menu_sel;
        break;
    case V_BTSCAN:
        s_m.screen = SCR_MESSAGE;
        s_m.hint_top = HINT_NONE;
        s_m.hint_bottom = HINT_BACK;
        clear_msg(STR(COMMON_BLUETOOTH));
        msg_line(0, MSG_NORMAL, "%s", STR(MENU_BT_SCANNING));
        msg_line(2, MSG_SMALL, "%s", STR(MENU_BT_HINT1));
        msg_line(3, MSG_SMALL, "%s", STR(MENU_BT_HINT2));
        break;
    case V_BTLIST:
        s_m.screen = SCR_MENU;
        s_m.hint_top = HINT_OK;
        s_m.hint_bottom = HINT_DOWN;
        STRF(s_m.menu_title, s_ndevs ? MENU_BT_CHOOSE : MENU_BT_NOTHING);
        for (int i = 0; i < s_ndevs; i++)
            snprintf(s_m.menu_items[i], sizeof s_m.menu_items[i], "%s", s_devs[i].name);
        menu_item(s_ndevs, MENU_BT_AGAIN);
        menu_item(s_ndevs + 1, COMMON_BACK);
        s_m.menu_count = s_ndevs + 2;
        s_m.menu_sel = s_menu_sel;
        break;
    case V_SETUP:
    {
        s_m.screen = SCR_MESSAGE;
        s_m.hint_top = HINT_NONE;
        s_m.hint_bottom = net_has_credentials() ? HINT_BACK : HINT_NONE;
        clear_msg(STR(SETUP_TITLE));
        net_try_t t = net_try_state();
        if (t == NET_TRY_RUNNING)
        {
            msg_line(0, MSG_NORMAL, "%s", STR(SETUP_TRYING));
            msg_line(1, MSG_ACCENT, STR(SETUP_TRYING_NAME), net_ssid());
            msg_line(3, MSG_SMALL, "%s", STR(SETUP_MAC));
            msg_line(4, MSG_BIG, "%s", net_mac());
        }
        else if (t == NET_TRY_OK)
        {
            msg_line(0, MSG_NORMAL, "%s", STR(SETUP_OK));
            msg_line(1, MSG_SMALL, "%s", STR(SETUP_WEB));
            msg_line(2, MSG_ACCENT, "http://%s", net_ip());
        }
        else
        {
            if (t == NET_TRY_FAILED)
            {
                msg_line(0, MSG_SMALL, "%s", STR(SETUP_FAILED));
                msg_line(1, MSG_SMALL, STR(SETUP_AGAIN), net_ap_ssid());
            }
            else
            {
                msg_line(0, MSG_SMALL, STR(SETUP_JOIN), net_ap_ssid());
                msg_line(1, MSG_SMALL, "%s", STR(SETUP_OPEN));
            }
            msg_line(2, MSG_ACCENT, "http://192.168.4.1");
            msg_line(3, MSG_SMALL, "%s", STR(SETUP_MAC));
            msg_line(4, MSG_BIG, "%s", net_mac());
        }
        break;
    }
    case V_INFO:
        s_m.screen = SCR_MESSAGE;
        s_m.hint_top = HINT_NONE;
        s_m.hint_bottom = HINT_BACK;
        clear_msg(APP_NAME " " APP_VERSION);
        if (net == NET_CONNECTED)
        {
            msg_line(0, MSG_SMALL, STR(SETUP_INFO_WIFI), net_ssid(), net_rssi());
            msg_line(1, MSG_ACCENT, "http://%s", net_ip());
        }
        else
        {
            msg_line(0, MSG_SMALL, "%s", STR(SETUP_INFO_NO_WIFI));
        }
        msg_line(2, MSG_SMALL, "MAC: %s", net_mac());
        msg_line(3, MSG_SMALL, "Bluetooth: %s", bt_audio_peer_name()[0] ? bt_audio_peer_name() : "-");
        msg_line(4, MSG_SMALL, STR(SETUP_INFO_UPTIME), (int)(now_ms() / 60000));
        break;
    default:
        break;
    }
}

// Test pattern: border along the edges of the picture, colour fields, position of the buttons
static void draw_test(void)
{
    const uint16_t white = RGB(255, 255, 255), black = 0;
    gfx_fill(0, 0, LCD_WIDTH, LCD_HEIGHT, black);
    gfx_fill(0, 0, LCD_WIDTH, 1, white);
    gfx_fill(0, LCD_HEIGHT - 1, LCD_WIDTH, 1, white);
    gfx_fill(0, 0, 1, LCD_HEIGHT, white);
    gfx_fill(LCD_WIDTH - 1, 0, 1, LCD_HEIGHT, white);
    gfx_fill(12, 30, 56, 40, RGB(255, 0, 0));
    gfx_fill(74, 30, 56, 40, RGB(0, 255, 0));
    gfx_fill(136, 30, 56, 40, RGB(0, 0, 255));
    gfx_text(12, 72, 56, 20, &font_s, white, black, ALIGN_CENTER, "ROT");
    gfx_text(74, 72, 56, 20, &font_s, white, black, ALIGN_CENTER, "GRÜN");
    gfx_text(136, 72, 56, 20, &font_s, white, black, ALIGN_CENTER, "BLAU");
    gfx_text(4, 4, 150, 20, &font_s, white, black, ALIGN_LEFT, "Testbild - Rahmen ringsum?");
    gfx_text(4, 100, 190, 30, &font_m, white, black, ALIGN_LEFT, s_flip ? "Taster links?" : "Taster rechts?");
    int hx = s_flip ? 2 : LCD_WIDTH - 42;
    gfx_text(hx, 4, 40, 20, &font_s, RGB(255, 176, 0), black, ALIGN_CENTER, "oben");
    gfx_text(hx, LCD_HEIGHT - 24, 40, 20, &font_s, RGB(255, 176, 0), black, ALIGN_CENTER, "unten");
}

// ===================================================================
// Task
// ===================================================================

static void app_task(void *arg)
{
    int64_t next_draw = 0, next_poll = 0, next_vu = 0;
    msg_t m;
    for (;;)
    {
        bool dirty = false;
        if (xQueueReceive(s_q, &m, pdMS_TO_TICKS(10)) == pdTRUE)
        {
            handle(&m);
            dirty = true;
        }
        view_t before = s_view;
        int vol = s_volume, sta = s_station, sel = s_menu_sel;
        bool fav = settings_fav_only();
        poll_buttons();
        int64_t now = now_ms();

        if (now >= next_poll)
        {
            next_poll = now + 1000;
            bt_audio_poll();
            // EV_BT_VOLUME is lost if the queue is full. This check once per second makes up for it.
            sync_bt_volume();
            adopt_new_url();
            int rssi = net_rssi();
            if (rssi != 0) // 0: no connection or no measurement, the last level remains
                s_wifi_level = wifi_level(rssi, s_wifi_level);
        }
        // timed transitions
        if (s_view_until && now >= s_view_until)
            set_view(V_MAIN, 0);
        if (s_view == V_BTSCAN && !bt_audio_scanning())
        {
            s_ndevs = bt_audio_scan_results(s_devs, BT_SCAN_MAX);
            s_menu_sel = 0;
            set_view(V_BTLIST, MENU_VIEW_MS * 3);
        }
        if (s_view == V_SETUP && net_try_state() == NET_TRY_OK)
        {
            if (!s_setup_done_at)
            {
                s_setup_done_at = now + 8000; // leave the address on display for a moment
            }
            else if (now >= s_setup_done_at)
            {
                stop_setup();
            }
        }
        if (s_view == V_MAIN && net_state() == NET_AP)
            set_view(V_SETUP, 0); // this is the start page in setup mode
        apply_playback();
        if (s_save_at && now >= s_save_at)
        {
            s_save_at = 0;
            settings_set_volume(s_volume);
            settings_set_station(s_station);
        }

        if (s_shot_active && (now >= s_shot_next_by || now >= s_shot_end_by))
        {
            ESP_LOGW(TAG, "Bildschirmfoto abgebrochen, Block %d, die Übertragung stockt", s_shot_block);
            s_shot_active = false;
        }

        if (I18n_consumeLanguageChanged())
            s_force = true;
        dirty |= (before != s_view) || vol != s_volume || sta != s_station || sel != s_menu_sel || fav != settings_fav_only() || s_force;
        if (!s_shot_active && (dirty || now >= next_draw))
        {
            next_draw = now + 250;
            if (s_view == V_TEST)
            {
                if (s_force)
                {
                    draw_test();
                    s_force = false;
                }
                continue;
            }
            build_model();
            ui_draw(&s_m, s_force);
            s_force = false;
        }

        if (now >= next_vu)
        {
            // Fixed cycle, does not catch up after a longer pause
            next_vu = now - next_vu < VU_MS ? next_vu + VU_MS : now + VU_MS;
            step_vu();
            if (!s_shot_active && s_view == V_MAIN)
                ui_draw_vu(&s_m);
        }
    }
}

void app_start(void)
{
    gpio_config_t io = { .pin_bit_mask = 1ULL << PIN_BTN_GPIO0, .mode = GPIO_MODE_INPUT, .pull_up_en = GPIO_PULLUP_ENABLE };
    gpio_config(&io);
    io.pin_bit_mask = 1ULL << PIN_BTN_GPIO35; // input only, the pull-up is on the board
    io.pull_up_en = GPIO_PULLUP_DISABLE;
    gpio_config(&io);

    s_station = settings_station();
    s_volume = settings_volume();
    s_flip = settings_flip();
    radio_set_volume(s_volume);
    s_list_done = xSemaphoreCreateBinary();
    s_shot_done = xSemaphoreCreateBinary();
    s_q = xQueueCreate(12, sizeof(msg_t));
    ESP_LOGI(TAG, "Start: Platz %d, Lautstärke %d", s_station, s_volume);
    xTaskCreatePinnedToCore(app_task, "app", 4096, NULL, 4, NULL, 1);
}

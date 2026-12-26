// Copyright (C) 2026 DIYLAB-DE
// This file is part of TTGO-Radio, licensed under the GNU General Public License version 3, see LICENSE. Additional permissions under section 7 apply, see ADDITIONAL-PERMISSION.md.

#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include "esp_a2dp_api.h"
#include "esp_a2dp_legacy_api.h"
#include "esp_attr.h"
#include "esp_avrc_api.h"
#include "esp_bt.h"
#include "esp_bt_device.h"
#include "esp_bt_main.h"
#include "esp_gap_bt_api.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include "I18n.h"
#include "board.h"
#include "bt_audio.h"
#include "settings.h"

static const char *TAG = "bt";

#define CONNECT_TIMEOUT_MS 15000
#define RETRY_MS           12000
#define RETRY_PAUSE_MS     8000        ///< pause after a connection attempt has ended, during which the device can connect on its own
#define PEER_GRACE_MS      8000        ///< time the device gets to set up the audio connection after connecting on its own
#define HEAP_RESERVE       (12 * 1024) ///< free memory in bytes below which data_cb() delivers no audio data
#define TONE_PKT_SIZE      4112        ///< size in bytes the stack requests for the buffer of an audio packet
#define TONE_PKTS_MAX      3           ///< number of audio packets held at the same time above which data_cb() delivers no audio data
#define TONE_PKTS_SLOTS    8           ///< slots for the addresses of audio packets in use
#define STACK_LOG_TAG      "BT_APPL"   ///< tag the stack uses to log the audio path
#define AVRC_VOL_MAX       127         ///< highest volume in the value range of the device
#define AVRC_TL_COUNT      16          ///< number of labels the stack knows for commands to the device
#define VOL_ACK_TIMEOUT_MS 1000        ///< the radio waits this long for the confirmation of a volume it has set
#define VOL_TRIES          3           ///< highest number of attempts per step if the confirmation does not arrive
#define CAPS_RETRY_MS      2000        ///< interval between queries while the device has not named its notifications
#define CAPS_TRIES         4           ///< highest number of these queries per connection

static bt_pcm_cb_t s_pcm;
static bt_key_cb_t s_keys;
static bt_vol_cb_t s_vol_cb;
static volatile bt_state_t s_state = BT_NO_DEVICE;
static uint8_t s_peer[6];
static char s_peer_name[33];
static bool s_have_peer;
static int64_t s_state_since; ///< ms
static int64_t s_next_try;    ///< ms
static bool s_media_req;      ///< start of the audio channel requested

static volatile bool s_peer_dirty; ///< device or name changed in a callback, bt_audio_poll() stores both

static volatile uint32_t s_throttled; ///< cycles in which data_cb() delivered nothing because memory was low or too many audio packets were in use

// Record of the stack's audio packets: the heap hooks change it from any task and from interrupts
static portMUX_TYPE s_pkt_mux = portMUX_INITIALIZER_UNLOCKED;
static void *s_pkt[TONE_PKTS_SLOTS]; ///< addresses of the audio packets in use
static volatile uint8_t s_pkt_n;     ///< number of audio packets in use
static volatile uint8_t s_pkt_peak;  ///< highest number since start-up
static TaskHandle_t s_pkt_task;      ///< task of the stack that allocates the audio packets, known from the first call of data_cb()

static volatile bool s_link_up; ///< link to the selected device is up, no matter which side established it
static int64_t s_link_since;    ///< ms
static bool s_calling;          ///< the radio's own connection attempt is in progress, it accepts no incoming connection during that time

// Volume of the device: flags between the callbacks of the stack and the controller task
static volatile bool s_rc_up;       ///< control channel to the device is up
static volatile bool s_rc_new;      ///< control channel newly established, volume_service() starts its records afresh
static volatile bool s_caps_due;    ///< query for the notifications of the device is due
static volatile bool s_rn_due;      ///< registration for the next change notification is due
static volatile bool s_vol_cap;     ///< the device reports changes of its volume, which shows that its volume can be set over Bluetooth
static volatile bool s_vol_remote;  ///< the device has confirmed a volume in this connection and has followed the commands since
static volatile bool s_vol_busy;    ///< a command is under way, the confirmation is pending
static volatile int s_vol_now = -1; ///< volume most recently reported by the device from 0 to AVRC_VOL_MAX, -1 unknown
static atomic_int s_vol_peer = -1;  ///< volume changed on the device that the controller has not fetched yet, -1 none

// Volume of the device: only the controller task changes these values
static int s_step_want = -1;     ///< requested step, -1 none yet
static int s_step_sent = -1;     ///< step most recently sent to or adopted from the device, -1 none yet
static int64_t s_vol_busy_since; ///< ms
static int s_vol_tries;          ///< attempts for the requested step since the last confirmation
static int64_t s_caps_next;      ///< ms
static int s_caps_tries;
static uint8_t s_tl; ///< label of the most recently sent command

static SemaphoreHandle_t s_lock; ///< protects the search results
static RTC_SLOW_ATTR bt_dev_t s_found[BT_SCAN_MAX];
static int s_nfound;
static volatile bool s_scanning;
static int s_name_idx = -1; ///< device whose name is being queried

static int64_t now_ms(void)
{
    return esp_timer_get_time() / 1000;
}

static void set_state(bt_state_t st)
{
    if (st != s_state)
    {
        s_state = st;
        s_state_since = now_ms();
    }
}

bt_state_t bt_audio_state(void)
{
    return s_state;
}

const char *bt_audio_peer_name(void)
{
    return s_have_peer ? s_peer_name : "";
}

bool bt_audio_scanning(void)
{
    return s_scanning;
}

uint32_t bt_audio_throttled(void)
{
    return s_throttled;
}

int bt_audio_tone_pkts(int *peak)
{
    if (peak)
        *peak = s_pkt_peak;
    return s_pkt_n;
}

bool bt_audio_link_up(void)
{
    return s_link_up;
}

bool bt_audio_volume_remote(void)
{
    return s_vol_remote;
}

int bt_audio_volume_reported(void)
{
    return s_vol_now;
}

uint32_t bt_audio_streaming_ms(void)
{
    if (s_state != BT_STREAMING)
        return 0;
    int64_t d = now_ms() - s_state_since;
    return d > 0 ? (uint32_t)d : 0;
}

// ===================================================================
// Counting the audio packets of the stack
// ===================================================================

#ifndef CONFIG_HEAP_USE_HOOKS
#error "Die Zählung der Tonpakete braucht CONFIG_HEAP_USE_HOOKS. Nach einer Änderung an sdkconfig.defaults die Datei sdkconfig löschen."
#endif

// The IDF calls this function after every successful memory allocation. Only blocks of the size of an audio packet that are requested by the task of the audio path are counted.
void esp_heap_trace_alloc_hook(void *ptr, size_t size, uint32_t caps)
{
    (void)caps;
    if (size != TONE_PKT_SIZE || !s_pkt_task || xTaskGetCurrentTaskHandle() != s_pkt_task)
        return;
    portENTER_CRITICAL_SAFE(&s_pkt_mux);
    if (s_pkt_n < TONE_PKTS_SLOTS)
    {
        s_pkt[s_pkt_n] = ptr;
        s_pkt_n = s_pkt_n + 1;
        if (s_pkt_n > s_pkt_peak)
        {
            s_pkt_peak = s_pkt_n;
        }
    }
    portEXIT_CRITICAL_SAFE(&s_pkt_mux);
}

// The IDF calls this function after every release, the size of the block can no longer be queried then. An audio packet is therefore recognised by its address.
void esp_heap_trace_free_hook(void *ptr)
{
    if (s_pkt_n == 0)
        return;
    portENTER_CRITICAL_SAFE(&s_pkt_mux);
    for (int i = 0; i < s_pkt_n; i++)
    {
        if (s_pkt[i] == ptr)
        {
            s_pkt_n = s_pkt_n - 1;
            s_pkt[i] = s_pkt[s_pkt_n];
            break;
        }
    }
    portEXIT_CRITICAL_SAFE(&s_pkt_mux);
}

// ===================================================================
// PCM to the stack
// ===================================================================

static int32_t data_cb(uint8_t *data, int32_t len)
{
    if (!data || len <= 0)
        return 0;
    s_pkt_task = xTaskGetCurrentTaskHandle();
    // Without audio data, the stack creates no packet in this cycle and immediately returns the 4112 byte buffer allocated for it. Otherwise its queue grows to as many as 27 packets when the Bluetooth link is congested, more than fits into memory. The stack allocates the buffer before it asks for audio data here, s_pkt_n already includes it. Checking the free memory alone does not limit the packets: the check passes as soon as Wi-Fi briefly returns its receive buffers, and in a congestion the packet then stays queued.
    if (s_pkt_n > TONE_PKTS_MAX || heap_caps_get_free_size(MALLOC_CAP_DEFAULT) < HEAP_RESERVE)
    {
        s_throttled++;
        return 0;
    }
    size_t n = s_pcm ? s_pcm(data, (size_t)len) : 0;
    if (n < (size_t)len)
        memset(data + n, 0, (size_t)len - n);
    return len;
}

// ===================================================================
// A2DP
// ===================================================================

static void a2d_cb(esp_a2d_cb_event_t event, esp_a2d_cb_param_t *p)
{
    switch (event)
    {
    case ESP_A2D_CONNECTION_STATE_EVT:
        if (p->conn_stat.state == ESP_A2D_CONNECTION_STATE_CONNECTED)
        {
            ESP_LOGI(TAG, "A2DP verbunden");
            if (!s_have_peer || memcmp(s_peer, p->conn_stat.remote_bda, 6) != 0)
            {
                // A device has connected on its own - adopt it
                memcpy(s_peer, p->conn_stat.remote_bda, 6);
                s_have_peer = true;
                // Placeholder until the device answers with its name in ESP_BT_GAP_READ_REMOTE_NAME_EVT
                snprintf(s_peer_name, sizeof s_peer_name, "%s %02X%02X", STR(COMMON_DEVICE), s_peer[4], s_peer[5]);
                s_peer_dirty = true;
                esp_bt_gap_read_remote_name(s_peer);
            }
            if (!s_link_up)
            {
                s_link_since = now_ms();
                s_link_up = true;
            }
            s_media_req = false;
            set_state(BT_CONNECTED);
            esp_a2d_media_ctrl(ESP_A2D_MEDIA_CTRL_CHECK_SRC_RDY);
        }
        else if (p->conn_stat.state == ESP_A2D_CONNECTION_STATE_DISCONNECTED)
        {
            ESP_LOGI(TAG, "A2DP getrennt");
            if (s_state == BT_CONNECTING && s_link_up)
                ESP_LOGW(TAG, "Verbindungsaufbau gescheitert, obwohl die Funkverbindung zum Gerät besteht");
            s_media_req = false;
            set_state(s_have_peer ? BT_DISCONNECTED : BT_NO_DEVICE);
            s_next_try = now_ms() + RETRY_PAUSE_MS;
        }
        break;
    case ESP_A2D_MEDIA_CTRL_ACK_EVT:
        if (p->media_ctrl_stat.cmd == ESP_A2D_MEDIA_CTRL_CHECK_SRC_RDY)
        {
            if (p->media_ctrl_stat.status == ESP_A2D_MEDIA_CTRL_ACK_SUCCESS)
            {
                esp_a2d_media_ctrl(ESP_A2D_MEDIA_CTRL_START);
                s_media_req = true;
            }
        }
        else if (p->media_ctrl_stat.cmd == ESP_A2D_MEDIA_CTRL_START)
        {
            if (p->media_ctrl_stat.status == ESP_A2D_MEDIA_CTRL_ACK_SUCCESS)
            {
                ESP_LOGI(TAG, "Tonkanal offen");
                if (s_state == BT_CONNECTED)
                    set_state(BT_STREAMING);
            }
            else
            {
                s_media_req = false; // poll() tries again
            }
        }
        break;
    case ESP_A2D_AUDIO_STATE_EVT:
        if (p->audio_stat.state == ESP_A2D_AUDIO_STATE_STARTED)
        {
            if (s_state == BT_CONNECTED)
            {
                set_state(BT_STREAMING);
            }
        }
        else if (s_state == BT_STREAMING)
        {
            // The remote side has paused: restart while connected
            set_state(BT_CONNECTED);
            s_media_req = false;
        }
        break;
    default:
        break;
    }
}

// ===================================================================
// AVRCP: keys on the speaker
// ===================================================================

static void avrc_tg_cb(esp_avrc_tg_cb_event_t event, esp_avrc_tg_cb_param_t *p)
{
    if (event != ESP_AVRC_TG_PASSTHROUGH_CMD_EVT || !s_keys)
        return;
    if (p->psth_cmd.key_state != ESP_AVRC_PT_CMD_STATE_PRESSED)
        return;
    switch (p->psth_cmd.key_code)
    {
    case ESP_AVRC_PT_CMD_PLAY: s_keys(BT_KEY_PLAY); break;
    case ESP_AVRC_PT_CMD_PAUSE: s_keys(BT_KEY_PAUSE); break;
    case ESP_AVRC_PT_CMD_STOP: s_keys(BT_KEY_STOP); break;
    case ESP_AVRC_PT_CMD_FORWARD: s_keys(BT_KEY_NEXT); break;
    case ESP_AVRC_PT_CMD_BACKWARD: s_keys(BT_KEY_PREV); break;
    default: break;
    }
}

// ===================================================================
// AVRCP: volume of the device
// ===================================================================

static int step_to_avrc(int step)
{
    return (step * AVRC_VOL_MAX + VOLUME_MAX / 2) / VOLUME_MAX;
}

// Step 0 mutes the audio in the radio. It therefore only results from volume 0, any other volume gives at least step 1.
static int avrc_to_step(int vol)
{
    if (vol <= 0)
        return 0;
    int step = (vol * VOLUME_MAX + AVRC_VOL_MAX / 2) / AVRC_VOL_MAX;
    return step < 1 ? 1 : step;
}

static uint8_t next_tl(void)
{
    s_tl = (uint8_t)((s_tl + 1) % AVRC_TL_COUNT);
    return s_tl;
}

// Sends the pending volume commands to the device. Runs in the controller task, the callbacks of the stack only set flags.
static void volume_service(void)
{
    if (!s_rc_up)
        return;
    int64_t now = now_ms();
    if (s_rc_new)
    {
        s_rc_new = false;
        s_step_sent = -1;
        s_vol_tries = 0;
        s_caps_tries = 0;
        s_caps_next = now + CAPS_RETRY_MS;
    }
    if (!s_vol_cap)
    {
        // The query is sent as soon as the stack reports the capabilities of the device, before that the stack discards it silently. If that report or the answer does not arrive, the query is repeated.
        if (s_caps_due || (s_caps_tries < CAPS_TRIES && now >= s_caps_next))
        {
            s_caps_due = false;
            s_caps_tries++;
            s_caps_next = now + CAPS_RETRY_MS;
            esp_avrc_ct_send_get_rn_capabilities_cmd(next_tl());
        }
        return;
    }
    if (s_rn_due)
    {
        s_rn_due = false;
        esp_avrc_ct_send_register_notification_cmd(next_tl(), ESP_AVRC_RN_VOLUME_CHANGE, 0);
    }
    if (s_vol_busy)
    {
        if (now - s_vol_busy_since < VOL_ACK_TIMEOUT_MS)
            return;
        ESP_LOGW(TAG, "Gerät hat die Lautstärke nicht bestätigt (Stufe %d)", s_step_sent);
        s_vol_busy = false;
        if (s_vol_tries < VOL_TRIES)
        {
            s_step_sent = -1;
        }
        else if (s_vol_remote)
        {
            // The device no longer follows: until the next confirmation the radio attenuates the audio itself
            s_vol_remote = false;
            if (s_vol_cb)
            {
                s_vol_cb();
            }
        }
    }
    if (s_step_want < 0 || s_step_want == s_step_sent)
    {
        s_vol_tries = 0;
        return;
    }
    s_step_sent = s_step_want;
    s_vol_tries++;
    s_vol_busy_since = now;
    s_vol_busy = true;
    // A rejected command counts as a missing confirmation and is repeated after the same time
    esp_err_t e = esp_avrc_ct_send_set_absolute_volume_cmd(next_tl(), (uint8_t)step_to_avrc(s_step_sent));
    if (e != ESP_OK)
        ESP_LOGW(TAG, "Kommando zur Lautstärke nicht abgeschickt: %s", esp_err_to_name(e));
}

static void avrc_ct_cb(esp_avrc_ct_cb_event_t event, esp_avrc_ct_cb_param_t *p)
{
    switch (event)
    {
    case ESP_AVRC_CT_CONNECTION_STATE_EVT:
        ESP_LOGI(TAG, "Steuerkanal zum Gerät %s", p->conn_stat.connected ? "steht" : "beendet");
        s_vol_cap = false;
        s_vol_remote = false;
        s_vol_busy = false;
        s_rn_due = false;
        s_vol_now = -1;
        atomic_store(&s_vol_peer, -1);
        s_caps_due = false;
        s_rc_new = p->conn_stat.connected;
        s_rc_up = p->conn_stat.connected;
        break;
    case ESP_AVRC_CT_REMOTE_FEATURES_EVT:
        ESP_LOGI(TAG, "Fähigkeiten des Geräts: 0x%lx, als Ziel von Kommandos 0x%x",
                 (unsigned long)p->rmt_feats.feat_mask, (unsigned)p->rmt_feats.tg_feat_flag);
        s_caps_due = true;
        break;
    case ESP_AVRC_CT_GET_RN_CAPABILITIES_RSP_EVT:
    {
        bool cap = esp_avrc_rn_evt_bit_mask_operation(ESP_AVRC_BIT_MASK_OP_TEST, &p->get_rn_caps_rsp.evt_set,
                                                      ESP_AVRC_RN_VOLUME_CHANGE);
        ESP_LOGI(TAG, "Gerät nennt %d Meldungen, Lautstärke über Bluetooth: %s", (int)p->get_rn_caps_rsp.cap_count,
                 cap ? "ja" : "nein");
        if (cap && !s_vol_cap)
        {
            s_rn_due = true;
            s_vol_cap = true;
        }
        break;
    }
    case ESP_AVRC_CT_SET_ABSOLUTE_VOLUME_RSP_EVT:
        s_vol_now = p->set_volume_rsp.volume & AVRC_VOL_MAX;
        s_vol_busy = false;
        if (!s_vol_remote)
        {
            ESP_LOGI(TAG, "Gerät stellt die Lautstärke, bestätigt %d von %d", s_vol_now, AVRC_VOL_MAX);
            s_vol_remote = true;
        }
        break;
    case ESP_AVRC_CT_CHANGE_NOTIFY_EVT:
    {
        if (p->change_ntf.event_id != ESP_AVRC_RN_VOLUME_CHANGE)
            return;
        int vol = p->change_ntf.event_parameter.volume & AVRC_VOL_MAX;
        // The registration is valid for exactly one notification
        s_rn_due = true;
        // A notification with the previously confirmed value or during a pending command stems from the radio setting the volume. Treated as a change made on the device, it would overwrite the step selected on the radio with the rounded value of the device.
        if (!s_vol_busy && vol != s_vol_now)
            atomic_store(&s_vol_peer, vol);
        s_vol_now = vol;
        break;
    }
    default:
        return;
    }
    if (s_vol_cb)
        s_vol_cb();
}

// ===================================================================
// GAP: search and pairing
// ===================================================================

static void store_found(const uint8_t *bda, const char *name, int rssi)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    int i;
    for (i = 0; i < s_nfound; i++)
    {
        if (memcmp(s_found[i].bda, bda, 6) == 0)
        {
            break;
        }
    }
    if (i == s_nfound && s_nfound < BT_SCAN_MAX)
    {
        memset(&s_found[i], 0, sizeof s_found[i]);
        memcpy(s_found[i].bda, bda, 6);
        s_nfound++;
    }
    if (i < s_nfound)
    {
        if (name && name[0])
            snprintf(s_found[i].name, sizeof s_found[i].name, "%s", name);
        if (rssi > -128)
            s_found[i].rssi = (int8_t)rssi;
    }
    xSemaphoreGive(s_lock);
}

// After the search, queries the names of the devices that did not send one - one after the other.
static void request_next_name(void)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    int idx = -1;
    for (int i = s_name_idx + 1; i < s_nfound; i++)
    {
        if (!s_found[i].name[0])
        {
            idx = i;
            break;
        }
    }
    s_name_idx = idx < 0 ? s_nfound : idx;
    uint8_t bda[6];
    if (idx >= 0)
        memcpy(bda, s_found[idx].bda, 6);
    xSemaphoreGive(s_lock);
    if (idx >= 0)
        esp_bt_gap_read_remote_name(bda);
}

static void gap_cb(esp_bt_gap_cb_event_t event, esp_bt_gap_cb_param_t *p)
{
    switch (event)
    {
    case ESP_BT_GAP_DISC_RES_EVT:
    {
        uint32_t cod = 0;
        int rssi = -128;
        char name[33] = "";
        for (int i = 0; i < p->disc_res.num_prop; i++)
        {
            esp_bt_gap_dev_prop_t *pr = p->disc_res.prop + i;
            if (pr->type == ESP_BT_GAP_DEV_PROP_COD)
            {
                cod = *(uint32_t *)pr->val;
            }
            else if (pr->type == ESP_BT_GAP_DEV_PROP_RSSI)
            {
                rssi = *(int8_t *)pr->val;
            }
            else if (pr->type == ESP_BT_GAP_DEV_PROP_BDNAME)
            {
                int n = pr->len < 32 ? pr->len : 32;
                memcpy(name, pr->val, (size_t)n);
                name[n] = 0;
            }
            else if (pr->type == ESP_BT_GAP_DEV_PROP_EIR && !name[0])
            {
                uint8_t len = 0;
                uint8_t *d = esp_bt_gap_resolve_eir_data(pr->val, ESP_BT_EIR_TYPE_CMPL_LOCAL_NAME, &len);
                if (!d)
                    d = esp_bt_gap_resolve_eir_data(pr->val, ESP_BT_EIR_TYPE_SHORT_LOCAL_NAME, &len);
                if (d)
                {
                    int n = len < 32 ? len : 32;
                    memcpy(name, d, (size_t)n);
                    name[n] = 0;
                }
            }
        }
        // audio devices only: speakers, headphones, car radios ...
        bool audio = esp_bt_gap_is_valid_cod(cod) &&
                     ((esp_bt_gap_get_cod_srvc(cod) & (ESP_BT_COD_SRVC_RENDERING | ESP_BT_COD_SRVC_AUDIO)) ||
                      esp_bt_gap_get_cod_major_dev(cod) == ESP_BT_COD_MAJOR_DEV_AV);
        ESP_LOGI(TAG, "gefunden: %02x:%02x:%02x:%02x:%02x:%02x cod=0x%06lx rssi=%d '%s'%s",
                 p->disc_res.bda[0], p->disc_res.bda[1], p->disc_res.bda[2], p->disc_res.bda[3],
                 p->disc_res.bda[4], p->disc_res.bda[5], (unsigned long)cod, rssi, name,
                 audio ? "" : " (kein Audio-Gerät)");
        if (audio)
            store_found(p->disc_res.bda, name, rssi);
        break;
    }
    case ESP_BT_GAP_DISC_STATE_CHANGED_EVT:
        if (p->disc_st_chg.state == ESP_BT_GAP_DISCOVERY_STOPPED)
        {
            ESP_LOGI(TAG, "Suche beendet, %d Audio-Geräte", s_nfound);
            s_name_idx = -1;
            request_next_name();
            s_scanning = false;
        }
        break;
    case ESP_BT_GAP_READ_REMOTE_NAME_EVT:
        if (p->read_rmt_name.stat == ESP_BT_STATUS_SUCCESS)
        {
            store_found(p->read_rmt_name.bda, (const char *)p->read_rmt_name.rmt_name, -128);
            if (s_have_peer && memcmp(p->read_rmt_name.bda, s_peer, 6) == 0 &&
                p->read_rmt_name.rmt_name[0])
            {
                snprintf(s_peer_name, sizeof s_peer_name, "%.32s", (const char *)p->read_rmt_name.rmt_name);
                s_peer_dirty = true;
            }
        }
        if (s_name_idx >= 0 && s_name_idx < s_nfound)
            request_next_name();
        break;
    case ESP_BT_GAP_AUTH_CMPL_EVT:
        if (p->auth_cmpl.stat == ESP_BT_STATUS_SUCCESS)
        {
            ESP_LOGI(TAG, "gekoppelt mit '%s'", p->auth_cmpl.device_name);
            if (s_have_peer && memcmp(p->auth_cmpl.bda, s_peer, 6) == 0 && p->auth_cmpl.device_name[0] &&
                strcmp(s_peer_name, (const char *)p->auth_cmpl.device_name) != 0)
            {
                snprintf(s_peer_name, sizeof s_peer_name, "%.32s", (const char *)p->auth_cmpl.device_name);
                s_peer_dirty = true;
            }
        }
        else
        {
            ESP_LOGW(TAG, "Kopplung fehlgeschlagen (%d)", p->auth_cmpl.stat);
        }
        break;
    case ESP_BT_GAP_PIN_REQ_EVT:
    {
        // old devices without "Secure Simple Pairing": the usual PIN 0000
        esp_bt_pin_code_t pin = { '0', '0', '0', '0' };
        esp_bt_gap_pin_reply(p->pin_req.bda, true, 4, pin);
        break;
    }
    case ESP_BT_GAP_CFM_REQ_EVT:
        esp_bt_gap_ssp_confirm_reply(p->cfm_req.bda, true);
        break;
    case ESP_BT_GAP_ACL_CONN_CMPL_STAT_EVT:
        if (p->acl_conn_cmpl_stat.stat == ESP_BT_STATUS_SUCCESS && s_have_peer &&
            memcmp(p->acl_conn_cmpl_stat.bda, s_peer, 6) == 0)
        {
            ESP_LOGI(TAG, "Funkverbindung zum Gerät steht");
            s_link_since = now_ms();
            s_link_up = true;
        }
        break;
    case ESP_BT_GAP_ACL_DISCONN_CMPL_STAT_EVT:
        if (s_have_peer && memcmp(p->acl_disconn_cmpl_stat.bda, s_peer, 6) == 0)
        {
            ESP_LOGI(TAG, "Funkverbindung zum Gerät beendet (Grund 0x%x)", (unsigned)p->acl_disconn_cmpl_stat.reason);
            s_link_up = false;
        }
        break;
    default:
        break;
    }
}

// ===================================================================
// Operation
// ===================================================================

void bt_audio_scan_start(void)
{
    if (s_scanning)
        return;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_nfound = 0;
    s_name_idx = -1;
    xSemaphoreGive(s_lock);
    s_scanning = true;
    // 8 * 1.28 s = about 10 s
    if (esp_bt_gap_start_discovery(ESP_BT_INQ_MODE_GENERAL_INQUIRY, 8, 0) != ESP_OK)
        s_scanning = false;
}

int bt_audio_scan_results(bt_dev_t *out, int max)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    int n = s_nfound < max ? s_nfound : max;
    memcpy(out, s_found, (size_t)n * sizeof(bt_dev_t));
    xSemaphoreGive(s_lock);
    for (int i = 0; i < n; i++)
    {
        if (!out[i].name[0])
        {
            snprintf(out[i].name, sizeof out[i].name, "%02X:%02X:%02X:%02X:%02X:%02X", out[i].bda[0],
                     out[i].bda[1], out[i].bda[2], out[i].bda[3], out[i].bda[4], out[i].bda[5]);
        }
    }
    return n;
}

void bt_audio_select(const bt_dev_t *dev)
{
    if (s_scanning)
        esp_bt_gap_cancel_discovery();
    if (s_have_peer && s_state >= BT_CONNECTING && memcmp(s_peer, dev->bda, 6) != 0)
        esp_a2d_source_disconnect(s_peer);
    if (!s_have_peer || memcmp(s_peer, dev->bda, 6) != 0)
        s_link_up = false;
    memcpy(s_peer, dev->bda, 6);
    snprintf(s_peer_name, sizeof s_peer_name, "%s", dev->name);
    s_have_peer = true;
    settings_set_bt_peer(s_peer, s_peer_name);
    ESP_LOGI(TAG, "Gerät gewählt: %s", s_peer_name);
    if (s_state < BT_CONNECTING)
        set_state(BT_DISCONNECTED);
    s_next_try = now_ms() + 1500; // let the search finish first
}

void bt_audio_forget(void)
{
    if (s_have_peer)
    {
        if (s_state >= BT_CONNECTING)
            esp_a2d_source_disconnect(s_peer);
        esp_bt_gap_remove_bond_device(s_peer);
    }
    s_have_peer = false;
    s_link_up = false;
    s_peer_name[0] = 0;
    settings_clear_bt_peer();
    set_state(BT_NO_DEVICE);
}

void bt_audio_set_volume(int step)
{
    if (step != s_step_want)
        s_vol_tries = 0;
    s_step_want = step;
    volume_service();
}

int bt_audio_volume_take(void)
{
    int vol = atomic_exchange(&s_vol_peer, -1);
    if (vol < 0)
        return -1;
    s_step_want = s_step_sent = avrc_to_step(vol);
    return s_step_sent;
}

void bt_audio_poll(void)
{
    int64_t now = now_ms();
    volume_service();
    if (s_peer_dirty)
    {
        // Clear before storing, a change during the write sets the flag again
        s_peer_dirty = false;
        if (s_have_peer)
            settings_set_bt_peer(s_peer, s_peer_name);
    }
    if (s_calling && s_state != BT_CONNECTING)
    {
        esp_bt_gap_set_scan_mode(ESP_BT_CONNECTABLE, ESP_BT_NON_DISCOVERABLE);
        s_calling = false;
    }
    switch (s_state)
    {
    case BT_DISCONNECTED:
    {
        // If the device connects on its own, it also sets up the audio connection. The radio holds back its own attempt for that long.
        bool peer_busy = s_link_up && now - s_link_since < PEER_GRACE_MS;
        if (s_have_peer && !s_scanning && now >= s_next_try && !peer_busy)
        {
            ESP_LOGI(TAG, "verbinde mit '%s' ...%s", s_peer_name, s_link_up ? " (Funkverbindung besteht)" : "");
            set_state(BT_CONNECTING);
            if (!s_link_up)
            {
                // Accept no incoming connection during the radio's own call, otherwise the two calls collide
                esp_bt_gap_set_scan_mode(ESP_BT_NON_CONNECTABLE, ESP_BT_NON_DISCOVERABLE);
                s_calling = true;
            }
            if (esp_a2d_source_connect(s_peer) != ESP_OK)
            {
                set_state(BT_DISCONNECTED);
                s_next_try = now + RETRY_MS;
            }
        }
        break;
    }
    case BT_CONNECTING:
        if (now - s_state_since > CONNECT_TIMEOUT_MS)
        {
            set_state(BT_DISCONNECTED);
            s_next_try = now + RETRY_MS;
        }
        break;
    case BT_CONNECTED:
        // Audio channel not open yet: ask again
        if (!s_media_req && now - s_state_since > 1000)
        {
            esp_a2d_media_ctrl(ESP_A2D_MEDIA_CTRL_CHECK_SRC_RDY);
            s_state_since = now;
        }
        else if (s_media_req && now - s_state_since > 5000)
        {
            s_media_req = false;
            s_state_since = now;
        }
        break;
    default:
        break;
    }
}

void bt_audio_init(bt_pcm_cb_t pcm, bt_key_cb_t keys, bt_vol_cb_t vol)
{
    s_pcm = pcm;
    s_keys = keys;
    s_vol_cb = vol;
    s_lock = xSemaphoreCreateMutex();
    s_have_peer = settings_bt_peer(s_peer, s_peer_name, sizeof s_peer_name);

    // Classic only: the BLE memory of the Bluetooth controller goes back to the heap
    esp_bt_controller_mem_release(ESP_BT_MODE_BLE);
    esp_bt_controller_config_t cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_bt_controller_init(&cfg));
    ESP_ERROR_CHECK(esp_bt_controller_enable(ESP_BT_MODE_CLASSIC_BT));
    esp_bluedroid_config_t bcfg = BT_BLUEDROID_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_bluedroid_init_with_cfg(&bcfg));
    ESP_ERROR_CHECK(esp_bluedroid_enable());
    // The stack reports every cycle without audio data with two warnings. The output runs in the Bluetooth task and holds it up for several milliseconds per cycle.
    esp_log_level_set(STACK_LOG_TAG, ESP_LOG_ERROR);

    // Pairing without confirmation, the radio presents itself as a device without input and output
    esp_bt_io_cap_t iocap = ESP_BT_IO_CAP_NONE;
    esp_bt_gap_set_security_param(ESP_BT_SP_IOCAP_MODE, &iocap, sizeof iocap);
    esp_bt_pin_code_t pin = { 0 };
    esp_bt_gap_set_pin(ESP_BT_PIN_TYPE_VARIABLE, 0, pin);

    esp_bt_gap_set_device_name(APP_NAME);
    esp_bt_gap_register_callback(gap_cb);

    // Initialise AVRCP before A2DP (required by the stack)
    esp_avrc_ct_init();
    esp_avrc_ct_register_callback(avrc_ct_cb);
    esp_avrc_tg_init();
    esp_avrc_tg_register_callback(avrc_tg_cb);
    esp_avrc_psth_bit_mask_t keyset = { 0 };
    esp_avrc_psth_bit_mask_operation(ESP_AVRC_BIT_MASK_OP_SET, &keyset, ESP_AVRC_PT_CMD_PLAY);
    esp_avrc_psth_bit_mask_operation(ESP_AVRC_BIT_MASK_OP_SET, &keyset, ESP_AVRC_PT_CMD_PAUSE);
    esp_avrc_psth_bit_mask_operation(ESP_AVRC_BIT_MASK_OP_SET, &keyset, ESP_AVRC_PT_CMD_STOP);
    esp_avrc_psth_bit_mask_operation(ESP_AVRC_BIT_MASK_OP_SET, &keyset, ESP_AVRC_PT_CMD_FORWARD);
    esp_avrc_psth_bit_mask_operation(ESP_AVRC_BIT_MASK_OP_SET, &keyset, ESP_AVRC_PT_CMD_BACKWARD);
    esp_avrc_tg_set_psth_cmd_filter(ESP_AVRC_PSTH_FILTER_SUPPORTED_CMD, &keyset);

    esp_a2d_register_callback(a2d_cb);
    esp_a2d_source_init();
    esp_a2d_source_register_data_callback(data_cb);

    // connectable (the speaker may connect on its own when switched on) but not discoverable
    esp_bt_gap_set_scan_mode(ESP_BT_CONNECTABLE, ESP_BT_NON_DISCOVERABLE);

    set_state(s_have_peer ? BT_DISCONNECTED : BT_NO_DEVICE);
    s_next_try = now_ms() + 2000;
    const uint8_t *a = esp_bt_dev_get_address();
    ESP_LOGI(TAG, "Bluetooth bereit, eigene Adresse %02x:%02x:%02x:%02x:%02x:%02x, Gerät: %s",
             a[0], a[1], a[2], a[3], a[4], a[5], s_have_peer ? s_peer_name : "(keins)");
}

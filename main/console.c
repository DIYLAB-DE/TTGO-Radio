// Copyright (C) 2026 DIYLAB-DE
// This file is part of TTGO-Radio, licensed under the GNU General Public License version 3, see LICENSE. Additional permissions under section 7 apply, see ADDITIONAL-PERMISSION.md.

// Diagnostics on the serial port (115200 baud): query the state and simulate operation. "h" lists the commands. Not needed for normal use.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include "driver/uart.h"
#include "esp_attr.h"
#include "esp_wifi.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "app.h"
#include "bt_audio.h"
#include "console.h"
#include "net.h"
#include "radio.h"
#include "settings.h"

// ===================================================================
// Test sink: draws PCM at the same rate as Bluetooth and measures the level
// ===================================================================

#define SINK_CHUNK 512  ///< bytes per read
#define SINK_STACK 3584 ///< includes the buffer for one read

static volatile bool s_sink_on;    ///< test sink switched on, false ends sink_task()
static volatile bool s_sink_alive; ///< sink_task() is running
static volatile float s_sink_db = -99;
static volatile int s_sink_fill_pct;

static void sink_task(void *arg)
{
    _Alignas(int16_t) uint8_t buf[SINK_CHUNK];
    TickType_t last = xTaskGetTickCount();
    uint32_t due = 0, got = 0, asked = 0;
    double sumsq = 0;
    int ticks = 0;
    for (;;)
    {
        vTaskDelayUntil(&last, pdMS_TO_TICKS(30));
        if (!s_sink_on)
            break;
        // The PCM buffer tolerates only one reader, with a connected device the Bluetooth stack is reading
        if (bt_audio_state() >= BT_CONNECTED)
        {
            due = 0;
            continue;
        }
        due += 5292; // 30 ms at 44.1 kHz stereo 16 bit
        while (due >= sizeof buf)
        {
            due -= sizeof buf;
            size_t n = radio_pcm_read(buf, sizeof buf);
            asked += sizeof buf;
            got += n;
            const int16_t *p = (const int16_t *)buf;
            for (size_t i = 0; i < n / 2; i++)
                sumsq += (double)p[i] * p[i];
        }
        // evaluate about once per second
        if (++ticks >= 33)
        {
            double rms = got ? sqrt(sumsq / (got / 2)) : 0;
            s_sink_db = rms > 0 ? (float)(20 * log10(rms / 32768.0)) : -99;
            s_sink_fill_pct = asked ? (int)(100ULL * got / asked) : 0;
            ticks = 0;
            got = asked = 0;
            sumsq = 0;
        }
    }
    s_sink_alive = false;
    vTaskDelete(NULL);
}

static void sink_set(bool on)
{
    if (on && !s_sink_alive)
    {
        s_sink_on = s_sink_alive = true;
        if (xTaskCreatePinnedToCore(sink_task, "test_sink", SINK_STACK, NULL, 6, NULL, 1) != pdPASS)
        {
            s_sink_on = s_sink_alive = false;
            printf("sink: zu wenig Speicher\n");
        }
    }
    else if (!on)
    {
        s_sink_on = false;
        while (s_sink_alive)
            vTaskDelay(pdMS_TO_TICKS(10));
    }
    app_post(EV_TEST_SINK, s_sink_on);
}

// ===================================================================
// Output
// ===================================================================

static void print_status(void)
{
    radio_status_t st;
    radio_get_status(&st);
    char name[STATION_NAME_MAX] = "";
    stations_get(app_station(), name, sizeof name, NULL, 0);
    printf("heap: frei=%u min=%u größter_block=%u\n",
           (unsigned)heap_caps_get_free_size(MALLOC_CAP_DEFAULT),
           (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_DEFAULT),
           (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_DEFAULT));
    printf("wlan: zustand=%d ssid='%s' ip=%s rssi=%d\n", (int)net_state(), net_ssid(), net_ip(), net_rssi());
    int pkts_peak;
    int pkts = bt_audio_tone_pkts(&pkts_peak);
    printf("bt: zustand=%d gerät='%s' suche=%d gedrosselt=%u funk=%d regler=%s gemeldet=%d pakete=%d höchstens=%d\n", (int)bt_audio_state(),
           bt_audio_peer_name(), (int)bt_audio_scanning(), (unsigned)bt_audio_throttled(), (int)bt_audio_link_up(),
           bt_audio_volume_remote() ? "gerät" : "radio", bt_audio_volume_reported(), pkts, pkts_peak);
    printf("radio: zustand=%d platz=%d '%s' lautst=%d wunsch=%d\n", (int)st.state, app_station(), name,
           app_volume(), (int)app_want_play());
    printf("liste: sender=%d favoriten=%d auswahl=%s revision=%u\n", stations_count(), stations_favourites(),
           settings_fav_only() ? "favoriten" : "alle", (unsigned)stations_rev());
    printf("       %d kbit/s %d Hz %dch puffer=%d%% rahmen=%u fehler=%u nachpuffern=%u lücken=%u\n",
           st.bitrate_kbps, st.sample_rate, st.channels, st.buf_pct, (unsigned)st.frames,
           (unsigned)st.dec_errors, (unsigned)st.rebuffers, (unsigned)st.pcm_gaps);
    printf("       titel='%s' name='%s' fehlertext='%s'\n", st.title, st.name, st.error);
    if (s_sink_on)
        printf("test-abnehmer: pegel=%.1f dBFS geliefert=%d%%\n", (double)s_sink_db, s_sink_fill_pct);
}

static void print_tasks(void)
{
    static const char states[] = { [eRunning] = 'X', [eReady] = 'R', [eBlocked] = 'B', [eSuspended] = 'S', [eDeleted] = 'D' };
    UBaseType_t max = uxTaskGetNumberOfTasks() + 2; // uxTaskGetSystemState() returns nothing if more tasks are running by then than there is space for
    TaskStatus_t *list = malloc(max * sizeof *list);
    if (!list)
        return;
    configRUN_TIME_COUNTER_TYPE total = 0;
    UBaseType_t n = uxTaskGetSystemState(list, max, &total);
    total /= 100;
    printf("Task             Zust Prio Stack-frei  Nr Kern   Laufzeit Anteil\n");
    for (UBaseType_t i = 0; i < n; i++)
    {
        const TaskStatus_t *t = &list[i];
        printf("%-16s %c    %4u %10u %3u %4d %10u %5u%%\n", t->pcTaskName, states[t->eCurrentState], (unsigned)t->uxCurrentPriority,
               (unsigned)t->usStackHighWaterMark, (unsigned)t->xTaskNumber, t->xCoreID == tskNO_AFFINITY ? -1 : (int)t->xCoreID,
               (unsigned)t->ulRunTimeCounter, (unsigned)(total ? t->ulRunTimeCounter / total : 0));
    }
    free(list);
}

// Fetches the radio's own web interface over loopback - checks server and interface without Wi-Fi. In the text, \t and \n stand for tab and line end.
static void http_cmd(char *arg)
{
    char *method = arg, *path = strchr(arg, ' ');
    if (!path)
    {
        printf("Aufruf: http GET|POST /pfad [text]\n");
        return;
    }
    *path++ = 0;
    char *body = strchr(path, ' ');
    if (body)
    {
        *body++ = 0;
        char *o = body;
        // convert \t and \n
        for (char *p = body; *p; p++)
        {
            if (p[0] == '\\' && p[1] == 't')
            {
                *o++ = '\t';
                p++;
            }
            else if (p[0] == '\\' && p[1] == 'n')
            {
                *o++ = '\n';
                p++;
            }
            else
            {
                *o++ = *p;
            }
        }
        *o = 0;
    }
    size_t blen = body ? strlen(body) : 0;
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(80), .sin_addr.s_addr = htonl(0x7F000001) };
    struct timeval tv = { .tv_sec = 8 };
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    if (fd < 0 || connect(fd, (struct sockaddr *)&a, sizeof a) != 0)
    {
        printf("http: keine Verbindung\n");
        close(fd);
        return;
    }

    enum
    {
        CAP = 1500
    };

    char *buf = malloc(CAP + 1);
    if (!buf)
    {
        close(fd);
        return;
    }
    int n = snprintf(buf, CAP, "%s %s HTTP/1.0\r\nHost: localhost\r\nContent-Type: text/plain\r\n"
                               "Content-Length: %u\r\n\r\n",
                     method, path, (unsigned)blen);
    send(fd, buf, (size_t)n, 0);
    if (blen)
        send(fd, body, blen, 0);
    size_t total = 0, kept = 0, want = 0;
    for (;;)
    {
        char tmp[256];
        int r = (int)recv(fd, tmp, sizeof tmp, 0);
        if (r <= 0)
            break;
        for (int i = 0; i < r && kept < CAP; i++)
            buf[kept++] = tmp[i];
        total += (size_t)r;
        buf[kept] = 0;
        // The server keeps the connection open, the end follows from Content-Length
        if (!want)
        {
            char *he = strstr(buf, "\r\n\r\n");
            char *cl = strstr(buf, "Content-Length:");
            if (he && cl && cl < he)
                want = (size_t)(he + 4 - buf) + (size_t)atoi(cl + 15);
        }
        if (want && total >= want)
            break;
    }
    close(fd);
    buf[kept] = 0;
    char *sep = strstr(buf, "\r\n\r\n");
    char *eol = strstr(buf, "\r\n");
    if (eol)
        *eol = 0;
    printf("http: %s | %u Byte gesamt\n", buf, (unsigned)total);
    if (sep)
        printf("BODY<<<%s>>>\n", sep + 4);
    free(buf);
}

static void help(void)
{
    printf("s Status | t Tasks | n/p Sender vor/zurück | play N Platz ab 0 | stop | go | v N Lautstärke\n"
           "scan BT-Suche | devs Treffer | sel N wählen | forget | ap Einrichtung | apoff\n"
           "btn t|b|T|B|x  Taster (kurz oben/unten, halten oben/unten, beide)\n"
           "sink 1|0 Test-Abnehmer statt Bluetooth | lang de|en | flip | lcd Testbild | reboot\n"
           "http GET|POST /pfad [text]  eigene Weboberfläche abrufen | wifireset WLAN-Daten löschen\n");
}

static void run(char *line)
{
    char *arg = strchr(line, ' ');
    if (arg)
        *arg++ = 0;
    int n = arg ? atoi(arg) : 0;
    if (!strcmp(line, "s"))
    {
        print_status();
    }
    else if (!strcmp(line, "t"))
    {
        print_tasks();
    }
    else if (!strcmp(line, "n"))
    {
        app_post(EV_NEXT, 0);
    }
    else if (!strcmp(line, "p"))
    {
        app_post(EV_PREV, 0);
    }
    else if (!strcmp(line, "play") && arg)
    {
        app_post(EV_PLAY_INDEX, n);
    }
    else if (!strcmp(line, "stop"))
    {
        app_post(EV_STOP, 0);
    }
    else if (!strcmp(line, "go"))
    {
        app_post(EV_PLAY, 0);
    }
    else if (!strcmp(line, "v") && arg)
    {
        app_post(EV_VOLUME, n);
    }
    else if (!strcmp(line, "scan"))
    {
        app_post(EV_BT_SCAN, 0);
    }
    else if (!strcmp(line, "devs"))
    {
        bt_dev_t d[BT_SCAN_MAX];
        int k = bt_audio_scan_results(d, BT_SCAN_MAX);
        printf("%d Geräte%s\n", k, bt_audio_scanning() ? " (Suche läuft)" : "");
        for (int i = 0; i < k; i++)
            printf("  %d: '%s' %d dBm\n", i, d[i].name, d[i].rssi);
    }
    else if (!strcmp(line, "sel") && arg)
    {
        app_post(EV_BT_SELECT, n);
    }
    else if (!strcmp(line, "forget"))
    {
        app_post(EV_BT_FORGET, 0);
    }
    else if (!strcmp(line, "ap"))
    {
        app_post(EV_SETUP_START, 0);
    }
    else if (!strcmp(line, "apoff"))
    {
        app_post(EV_SETUP_STOP, 0);
    }
    else if (!strcmp(line, "btn") && arg)
    {
        int b = *arg == 't' ? BTN_TOP_SHORT : *arg == 'b' ? BTN_BOTTOM_SHORT
                                          : *arg == 'T'   ? BTN_TOP_HOLD
                                          : *arg == 'B'   ? BTN_BOTTOM_HOLD
                                                          : BTN_BOTH;
        app_post(EV_BUTTON, b);
    }
    else if (!strcmp(line, "sink") && arg)
    {
        sink_set(n != 0);
    }
    else if (!strcmp(line, "lang") && arg)
    {
        app_post(EV_LANGUAGE, arg[0] == 'e' ? 1 : 0);
    }
    else if (!strcmp(line, "flip"))
    {
        app_post(EV_FLIP, 0);
    }
    else if (!strcmp(line, "lcd"))
    {
        app_post(EV_LCD_TEST, 0);
    }
    else if (!strcmp(line, "http") && arg)
    {
        http_cmd(arg);
    }
    else if (!strcmp(line, "wifireset"))
    {
        esp_wifi_restore(); // delete the stored Wi-Fi credentials
        printf("WLAN-Daten gelöscht - nach Neustart beginnt die Einrichtung\n");
    }
    else if (!strcmp(line, "reboot"))
    {
        app_post(EV_RESTART, 0);
    }
    else if (line[0])
    {
        help();
    }
}

static void console_task(void *arg)
{
    static RTC_SLOW_ATTR char line[400];
    size_t len = 0;
    for (;;)
    {
        uint8_t c;
        if (uart_read_bytes(UART_NUM_0, &c, 1, pdMS_TO_TICKS(1000)) != 1)
            continue;
        if (c == '\n' || c == '\r')
        {
            line[len] = 0;
            if (len)
            {
                printf("> %s\n", line);
                run(line);
            }
            len = 0;
        }
        else if (len < sizeof line - 1 && c >= 0x20)
        {
            line[len++] = (char)c;
        }
    }
}

void console_start(void)
{
    uart_driver_install(UART_NUM_0, 256, 0, 0, NULL, 0);
    xTaskCreatePinnedToCore(console_task, "console", 3584, NULL, 2, NULL, 1);
}

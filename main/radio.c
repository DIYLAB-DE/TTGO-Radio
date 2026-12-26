// Copyright (C) 2026 DIYLAB-DE
// This file is part of TTGO-Radio, licensed under the GNU General Public License version 3, see LICENSE. Additional permissions under section 7 apply, see ADDITIONAL-PERMISSION.md.

#include <stdio.h>
#include <string.h>
#include "esp_attr.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/stream_buffer.h"
#include "freertos/task.h"

#include "I18n.h"
#include "board.h"
#include "decoder.h"
#include "radio.h"
#include "stream.h"

static const char *TAG = "radio";

// Buffer sizes. Both buffers are in internal memory, there is no PSRAM.
#define COMP_BUF_SIZE (8 * 1024)              ///< MP3 data: 0.5 s at 128 kbit/s
#define PREBUF_SIZE   (COMP_BUF_SIZE * 2 / 3) ///< MP3 data collected before playback starts: 0.34 s at 128 kbit/s
#define PCM_BUF_SIZE  (2 * 4608)              ///< two MP3 frames = about 52 ms
#define FEED_CHUNK    256                     ///< bytes per transfer to the decoder
#define URL_MAX       640
#define DEC_KEEP_MS   2000  ///< the decoder stays allocated if the delay before the next connection attempt is no longer than this
#define STABLE_MS     10000 ///< once a connection has delivered audio for this long, the delays after it ends start from the beginning again

typedef enum
{
    NET_IDLE,
    NET_CONNECTING,
    NET_RECEIVING,
    NET_FAILED
} net_phase_t;

static StreamBufferHandle_t s_comp, s_pcm;
static TaskHandle_t s_net_task;
static SemaphoreHandle_t s_lock; ///< protects address and texts

// Texts in RTC memory, where one access takes about 0.7 µs
static RTC_SLOW_ATTR char s_url[URL_MAX];
static RTC_SLOW_ATTR char s_title[128];
static RTC_SLOW_ATTR char s_name[64];

static volatile bool s_want;
static volatile uint32_t s_gen;     ///< counts every request (play/stop)
static volatile uint32_t s_dec_req; ///< network -> decoder: counts the orders to flush the buffer and to allocate or release the decoder
static volatile uint32_t s_dec_ack; ///< decoder -> network: order completed most recently
static volatile bool s_dec_want;    ///< content of the order: true allocate, false release, is set before s_dec_req is incremented
static volatile bool s_dec_open;    ///< result of the order: the decoder is allocated, valid once s_dec_ack has been updated
static volatile net_phase_t s_phase;
static volatile bool s_playing;
static volatile int s_volume = VOLUME_MAX / 2;

static volatile int s_err_key = -1; ///< I18n key of the last error, -1 = none
static uint32_t s_rebuffers, s_pcm_gaps;
static volatile bool s_pcm_running; ///< PCM has already been delivered

// ===================================================================
// Helpers
// ===================================================================

static bool valid_utf8(const char *s)
{
    const unsigned char *p = (const unsigned char *)s;
    while (*p)
    {
        if (*p < 0x80)
        {
            p++;
            continue;
        }
        int n = (*p >= 0xF0) ? 3 : (*p >= 0xE0) ? 2
                               : (*p >= 0xC0)   ? 1
                                                : -1;
        if (n < 0)
            return false;
        for (int i = 1; i <= n; i++)
        {
            if ((p[i] & 0xC0) != 0x80)
            {
                return false;
            }
        }
        p += n + 1;
    }
    return true;
}

// Stations send titles either as UTF-8 or as Latin-1 - convert both to UTF-8.
static void to_utf8(char *dst, size_t max, const char *src)
{
    if (valid_utf8(src))
    {
        size_t n = strlen(src);
        if (n >= max)
        {
            n = max - 1;
            // Cut in front of a character that no longer fits as a whole
            while (n > 0 && ((unsigned char)src[n] & 0xC0) == 0x80)
                n--;
        }
        memcpy(dst, src, n);
        dst[n] = 0;
        return;
    }
    size_t o = 0;
    for (const unsigned char *p = (const unsigned char *)src; *p && o + 3 < max; p++)
    {
        if (*p < 0x80)
        {
            dst[o++] = (char)*p;
        }
        else
        {
            dst[o++] = (char)(0xC0 | (*p >> 6));
            dst[o++] = (char)(0x80 | (*p & 0x3F));
        }
    }
    dst[o] = 0;
}

static void set_text(char *dst, size_t max, const char *src)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    to_utf8(dst, max, src);
    xSemaphoreGive(s_lock);
}

// ===================================================================
// Network task: fetches the stream
// ===================================================================

// Which user text belongs to which result (details are in the log).
static int error_key(stream_result_t r)
{
    switch (r)
    {
    case STREAM_ERR_URL:
    case STREAM_ERR_REDIRECT: return RADIO_ERR_ADDRESS;
    case STREAM_ERR_DNS: return RADIO_ERR_NOT_FOUND;
    case STREAM_ERR_CONNECT:
    case STREAM_ERR_TLS: return RADIO_ERR_UNREACHABLE;
    case STREAM_ERR_HTTP: return RADIO_ERR_STATION;
    case STREAM_ERR_FORMAT: return RADIO_ERR_NOT_MP3;
    case STREAM_ERR_TIMEOUT: return RADIO_ERR_SILENT;
    case STREAM_ERR_MEMORY: return COMMON_NO_MEMORY;
    default: return RADIO_ERR_LOST;
    }
}

typedef struct
{
    uint32_t gen;
    TickType_t first; ///< arrival of the first audio data, 0 = none yet
    TickType_t last;  ///< arrival of the most recent audio data
} run_ctx_t;

static bool cb_should_stop(void *ctx)
{
    return s_gen != ((run_ctx_t *)ctx)->gen;
}

static bool cb_on_info(void *ctx, const stream_info_t *info)
{
    if (!stream_is_mp3(info->content_type))
    {
        s_err_key = RADIO_ERR_NOT_MP3;
        ESP_LOGW(TAG, "nicht abspielbar: %s", info->content_type);
        return false;
    }
    set_text(s_name, sizeof s_name, info->icy_name);
    s_phase = NET_RECEIVING;
    ESP_LOGI(TAG, "Stream: %s, '%s', %d kbit/s, Titelinfos %s", info->content_type, info->icy_name,
             info->icy_br, info->metaint ? "ja" : "nein");
    return true;
}

static void cb_on_title(void *ctx, const char *title)
{
    set_text(s_title, sizeof s_title, title);
    ESP_LOGI(TAG, "Titel: %s", title);
}

static bool cb_on_audio(void *ctx, const uint8_t *data, size_t len)
{
    run_ctx_t *run = ctx;
    run->last = xTaskGetTickCount();
    if (!run->first)
        run->first = run->last;
    while (len > 0)
    {
        if (cb_should_stop(ctx))
            return false;
        size_t n = xStreamBufferSend(s_comp, data, len, pdMS_TO_TICKS(100));
        data += n;
        len -= n;
    }
    return true;
}

// Makes the decoder task flush the MP3 buffer and allocate or release the decoder. Waits for the result, the decoder task never blocks for more than 100 ms at a time. Returns whether the decoder is allocated.
static bool dec_request(bool open)
{
    s_dec_want = open;
    s_dec_req = s_dec_req + 1;
    while (s_dec_ack != s_dec_req)
        vTaskDelay(pdMS_TO_TICKS(10));
    return s_dec_open;
}

static void net_task(void *arg)
{
    char url[URL_MAX];
    run_ctx_t ctx;
    const stream_cb_t cb = { cb_on_audio, cb_on_title, cb_on_info, cb_should_stop, &ctx };
    int fails = 0;
    uint32_t last_gen = 0;

    for (;;)
    {
        // A request that ended stream_run() leaves its notification pending, it would cut short the wait after the next failure. Must be cleared before s_want and s_gen are read, a later request then wakes the task again.
        ulTaskNotifyTake(pdTRUE, 0);
        if (!s_want)
        {
            s_phase = NET_IDLE;
            if (s_dec_open)
                dec_request(false);
            ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(500));
            continue;
        }
        uint32_t gen = s_gen;
        bool fresh = gen != last_gen;
        if (fresh)
        {
            last_gen = gen;
            fails = 0;
            xSemaphoreTake(s_lock, portMAX_DELAY);
            s_title[0] = s_name[0] = 0;
            s_err_key = -1;
            xSemaphoreGive(s_lock);
        }
        xSemaphoreTake(s_lock, portMAX_DELAY);
        strcpy(url, s_url);
        xSemaphoreGive(s_lock);

        // The network task fetches data only for an allocated decoder, otherwise nothing would consume it. When reconnecting to the same station, a decoder that is still allocated is left alone, the rest in the MP3 buffer bridges the gap.
        s_phase = NET_CONNECTING;
        ctx = (run_ctx_t){ .gen = gen };
        int http = 0;
        stream_result_t r = STREAM_ERR_MEMORY;
        if ((!fresh && s_dec_open) || dec_request(true))
        {
            ESP_LOGI(TAG, "verbinde: %s", url);
            r = stream_run(url, &cb, &http);
        }
        if (s_gen != gen)
            continue; // there is a new request
        ESP_LOGW(TAG, "Stream beendet: %s (HTTP %d)", stream_result_text(r), http);
        s_err_key = error_key(r);
        s_phase = NET_FAILED;
        // A connection that breaks off right away does not reset the count, otherwise the radio would keep querying a faulty station without pause
        if (ctx.last - ctx.first >= pdMS_TO_TICKS(STABLE_MS))
            fails = 0;
        fails++;
        // Delay before the next attempt. With the wrong format, repeating is pointless.
        int wait_ms = (r == STREAM_ERR_FORMAT) ? 3600 * 1000 : (r == STREAM_EOF && fails == 1) ? 500
                                                           : fails <= 2                        ? 2000
                                                           : fails <= 5                        ? 5000
                                                                                               : 15000;
        if (wait_ms > DEC_KEEP_MS && s_dec_open)
            dec_request(false);
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(wait_ms));
    }
}

// ===================================================================
// Decoder task
// ===================================================================

static bool pcm_out(void *ctx, const int16_t *pcm, int frames)
{
    const uint8_t *p = (const uint8_t *)pcm;
    size_t len = (size_t)frames * 4;
    while (len > 0)
    {
        if (s_dec_ack != s_dec_req)
            return false; // new order: discard the rest
        size_t n = xStreamBufferSend(s_pcm, p, len, pdMS_TO_TICKS(50));
        p += n;
        len -= n;
    }
    return true;
}

static void dec_task(void *arg)
{
    static uint8_t chunk[FEED_CHUNK];
    int empty = 0;
    bool open = false;
    int vol = -1;

    for (;;)
    {
        if (s_dec_ack != s_dec_req)
        {
            uint32_t req = s_dec_req;
            while (xStreamBufferReceive(s_comp, chunk, sizeof chunk, 0) > 0)
            {
            }
            // The decoder is only allocated while playing, otherwise its 31 KB are free
            if (s_dec_want)
            {
                open = dec_open();
                if (!open)
                    ESP_LOGE(TAG, "kein Speicher für den Dekoder");
            }
            else
            {
                dec_close();
                open = false;
            }
            vol = -1;
            s_playing = false;
            s_pcm_running = false;
            empty = 0;
            s_dec_open = open;
            s_dec_ack = req;
            continue;
        }
        if (!s_want || !open)
        {
            vTaskDelay(pdMS_TO_TICKS(20));
            continue;
        }
        if (vol != s_volume)
        {
            vol = s_volume;
            dec_set_volume(vol, VOLUME_MAX);
        }
        if (!s_playing)
        {
            if (xStreamBufferBytesAvailable(s_comp) < PREBUF_SIZE)
            {
                vTaskDelay(pdMS_TO_TICKS(20));
                continue;
            }
            s_playing = true;
            empty = 0;
        }
        size_t n = xStreamBufferReceive(s_comp, chunk, sizeof chunk, pdMS_TO_TICKS(100));
        if (n == 0)
        {
            // nothing for 300 ms: rebuffer
            if (++empty >= 3)
            {
                s_playing = false;
                s_rebuffers++;
                ESP_LOGW(TAG, "Puffer leer - puffere neu");
            }
            continue;
        }
        empty = 0;
        dec_feed(chunk, n, pcm_out, NULL);
    }
}

// ===================================================================
// Interface
// ===================================================================

size_t radio_pcm_read(uint8_t *dst, size_t len)
{
    size_t n = xStreamBufferReceive(s_pcm, dst, len, 0);
    if (n)
        s_pcm_running = true;
    else if (s_pcm_running && s_playing)
        s_pcm_gaps++; // audible gap
    return n;
}

void radio_play(const char *url)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    snprintf(s_url, sizeof s_url, "%s", url);
    s_want = true;
    s_gen++;
    xSemaphoreGive(s_lock);
    xTaskNotifyGive(s_net_task);
}

void radio_stop(void)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_want = false;
    s_gen++;
    xSemaphoreGive(s_lock);
    xTaskNotifyGive(s_net_task);
}

void radio_set_volume(int step)
{
    s_volume = step;
}

void radio_take_peaks(uint16_t peak[2])
{
    dec_take_peaks(peak);
}

void radio_get_status(radio_status_t *st)
{
    memset(st, 0, sizeof *st);
    net_phase_t ph = s_phase;
    if (!s_want)
        st->state = RADIO_STATE_STOPPED;
    else if (s_playing)
        st->state = RADIO_STATE_PLAYING;
    else if (ph == NET_FAILED)
        st->state = RADIO_STATE_ERROR;
    else if (ph == NET_RECEIVING)
        st->state = RADIO_STATE_BUFFERING;
    else
        st->state = RADIO_STATE_CONNECTING;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    strcpy(st->title, s_title);
    strcpy(st->name, s_name);
    int ek = s_err_key;
    snprintf(st->error, sizeof st->error, "%s", ek >= 0 ? STR(ek) : "");
    xSemaphoreGive(s_lock);
    dec_stats_t ds;
    dec_get_stats(&ds);
    st->bitrate_kbps = ds.bitrate_kbps;
    st->sample_rate = ds.sample_rate;
    st->channels = ds.channels;
    st->frames = ds.frames;
    st->dec_errors = ds.errors;
    st->rebuffers = s_rebuffers;
    st->pcm_gaps = s_pcm_gaps;
    st->buf_pct = (int)(xStreamBufferBytesAvailable(s_comp) * 100 / COMP_BUF_SIZE);
}

void radio_init(void)
{
    s_lock = xSemaphoreCreateMutex();
    // Get the large buffers right at start-up, before the heap is fragmented
    s_comp = xStreamBufferCreate(COMP_BUF_SIZE, 1);
    s_pcm = xStreamBufferCreate(PCM_BUF_SIZE, 1);
    if (!s_comp || !s_pcm)
    {
        ESP_LOGE(TAG, "kein Speicher für die Puffer");
        abort();
    }
    // Decoder on core 1 - core 0 belongs to Wi-Fi and Bluetooth
    xTaskCreatePinnedToCore(dec_task, "radio_dec", 3072, NULL, 7, NULL, 1);
    xTaskCreatePinnedToCore(net_task, "radio_net", 4608, NULL, 5, &s_net_task, 1);
}

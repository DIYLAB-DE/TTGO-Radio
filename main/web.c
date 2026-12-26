// Copyright (C) 2026 DIYLAB-DE
// This file is part of TTGO-Radio, licensed under the GNU General Public License version 3, see LICENSE. Additional permissions under section 7 apply, see ADDITIONAL-PERMISSION.md.

// Web interface: one embedded page and a small API. Responses are sent directly or in small pieces.
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "I18n.h"
#include "app.h"
#include "board.h"
#include "bt_audio.h"
#include "gfx.h"
#include "net.h"
#include "radio.h"
#include "settings.h"
#include "web.h"

#define REV_LINE_MAX    11    ///< longest revision line including the line end
#define WIFI_BODY_MAX   128   ///< longest request body with Wi-Fi credentials
#define WIFI_SWITCH_MS  300   ///< time for the answer to reach the browser before the radio leaves the current network
#define BODY_TIMEOUT_MS 30000 ///< time limit for receiving a request body. If Wi-Fi packets are lost during playback, a long station list stalls for more than 10 s and then arrives after all.

#define SHOT_HEAP_GOOD   (33 * 1024) ///< screenshot: free memory in bytes from which the next block follows without waiting
#define SHOT_HEAP_LOW    (26 * 1024) ///< screenshot: free memory in bytes below which no block is sent
#define SHOT_PAUSE_MS    10          ///< screenshot: pause after each block and interval of the memory checks
#define SHOT_WAIT_MAX_MS 60          ///< screenshot: longest wait for SHOT_HEAP_GOOD
#define SHOT_LOW_MAX_MS  2500        ///< screenshot: longest wait for SHOT_HEAP_LOW. Longer than the time limit of the controller, the capture has then ended
#define BMP_HEAD_BYTES   66          ///< file header, image header and colour masks
#define BMP_DATA_BYTES   (LCD_WIDTH * LCD_HEIGHT * 2)
#define BMP_BYTES        (BMP_HEAD_BYTES + BMP_DATA_BYTES)
#define LE16(v)          (uint8_t)(v), (uint8_t)((v) >> 8)
#define LE32(v)          LE16(v), LE16((v) >> 16)

static const char *TAG = "web";

extern const char index_html_start[] asm("_binary_index_html_start");
extern const char index_html_end[] asm("_binary_index_html_end");

// The server handles requests one after the other, all handlers share this buffer. It is in RTC memory, where one access takes about 0.7 µs.
static RTC_SLOW_ATTR WORD_ALIGNED_ATTR char s_buf[1536];
static size_t s_len;

static void j_reset(void)
{
    s_len = 0;
    s_buf[0] = 0;
}

static void j_add(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

static void j_add(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(s_buf + s_len, sizeof s_buf - s_len, fmt, ap);
    va_end(ap);
    if (n > 0)
    {
        s_len += (size_t)n;
        if (s_len >= sizeof s_buf)
            s_len = sizeof s_buf - 1;
    }
}

// Appends a JSON string in quotation marks.
static void j_str(const char *s)
{
    if (s_len + 3 >= sizeof s_buf)
        return;
    s_buf[s_len++] = '"';
    for (; *s && s_len + 8 < sizeof s_buf; s++)
    {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\')
        {
            s_buf[s_len++] = '\\';
            s_buf[s_len++] = (char)c;
        }
        else if (c < 0x20)
        {
            s_len += (size_t)snprintf(s_buf + s_len, 8, "\\u%04x", c);
        }
        else
        {
            s_buf[s_len++] = (char)c;
        }
    }
    s_buf[s_len++] = '"';
    s_buf[s_len] = 0;
}

static esp_err_t send_json(httpd_req_t *req)
{
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_send(req, s_buf, (ssize_t)s_len);
}

static esp_err_t h_index(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    return httpd_resp_send(req, index_html_start, index_html_end - index_html_start - 1);
}

static esp_err_t h_status(httpd_req_t *req)
{
    radio_status_t st;
    radio_get_status(&st);
    char name[STATION_NAME_MAX] = "";
    stations_get(app_station(), name, sizeof name, NULL, 0);

    j_reset();
    j_add("{\"ver\":\"" APP_VERSION "\",\"lang\":\"%s\",\"heap\":%u,\"minheap\":%u,\"uptime\":%u,",
          I18n_languageCode(), (unsigned)heap_caps_get_free_size(MALLOC_CAP_DEFAULT),
          (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_DEFAULT),
          (unsigned)(esp_timer_get_time() / 1000000));
    j_add("\"vol\":%d,\"volmax\":%d,\"station\":%d,\"count\":%d,\"rev\":%u,\"fav\":%s,\"play\":%s,\"sink\":%s,",
          app_volume(), VOLUME_MAX, app_station(), stations_count(), (unsigned)stations_rev(),
          settings_fav_only() ? "true" : "false",
          app_want_play() ? "true" : "false", app_test_sink() ? "true" : "false");
    j_add("\"bright\":%d,\"wifi\":{\"ssid\":", settings_brightness());
    j_str(net_ssid());
    j_add(",\"ip\":\"%s\",\"mac\":\"%s\",\"rssi\":%d,\"ap\":%s,\"try\":%d},", net_ip(), net_mac(),
          net_rssi(), net_state() == NET_AP ? "true" : "false", (int)net_try_state());
    j_add("\"bt\":{\"state\":%d,\"name\":", (int)bt_audio_state());
    j_str(bt_audio_peer_name());
    j_add("},\"radio\":{\"state\":%d,\"name\":", (int)st.state);
    j_str(name);
    j_add(",\"title\":");
    j_str(st.state == RADIO_STATE_PLAYING || st.state == RADIO_STATE_BUFFERING ? (st.title[0] ? st.title : st.name) : "");
    j_add(",\"err\":");
    j_str(st.error);
    j_add(",\"bitrate\":%d,\"rate\":%d,\"buf\":%d,\"rebuf\":%u,\"gaps\":%u}}", st.bitrate_kbps,
          st.sample_rate, st.buf_pct, (unsigned)st.rebuffers, (unsigned)st.pcm_gaps);
    return send_json(req);
}

// Sends past the HTTP framework of the server. Returns false if the connection is broken or nothing was accepted for 5 s (send_wait_timeout).
static bool send_raw(httpd_req_t *req, const void *data, size_t len)
{
    const char *p = data;
    while (len > 0)
    {
        int n = httpd_send(req, p, len);
        if (n <= 0)
            return false;
        p += n;
        len -= (size_t)n;
    }
    return true;
}

// The list goes out from flash without a copy. It is valid until this task saves the next one.
static esp_err_t h_stations_get(httpd_req_t *req)
{
    size_t len;
    const char *text = stations_text(&len);
    char rev[REV_LINE_MAX + 1];
    int rev_len = snprintf(rev, sizeof rev, "%u\n", (unsigned)stations_rev());
    j_reset();
    j_add("HTTP/1.1 200 OK\r\nContent-Type: text/plain; charset=utf-8\r\nContent-Length: %u\r\n"
          "Cache-Control: no-store\r\n\r\n%s",
          (unsigned)(rev_len + len), rev);
    return send_raw(req, s_buf, s_len) && send_raw(req, text, len) ? ESP_OK : ESP_FAIL;
}

static esp_err_t send_text(httpd_req_t *req, const char *status, const char *text)
{
    httpd_resp_set_status(req, status);
    httpd_resp_set_type(req, "text/plain; charset=utf-8");
    return httpd_resp_sendstr(req, text);
}

static esp_err_t send_bad_request(httpd_req_t *req, unsigned key)
{
    return send_text(req, "400 Bad Request", STR(key));
}

// Browsers name the page that sends a POST request in the Origin header. Returns true if that page was not delivered by this radio. Requests without the header come from programs, not from web pages. Overwrites s_buf.
static bool foreign_origin(httpd_req_t *req)
{
    char *origin = s_buf, *host = s_buf + sizeof s_buf / 2;
    if (httpd_req_get_hdr_value_len(req, "Origin") == 0)
        return false;
    if (httpd_req_get_hdr_value_str(req, "Origin", origin, sizeof s_buf / 2) != ESP_OK ||
        httpd_req_get_hdr_value_str(req, "Host", host, sizeof s_buf / 2) != ESP_OK)
    {
        return true;
    }
    const char *p = strstr(origin, "://");
    return !p || strcasecmp(p + 3, host) != 0;
}

// Entry point of all POST requests, user_ctx holds the actual handler.
static esp_err_t h_post(httpd_req_t *req)
{
    if (foreign_origin(req))
    {
        ESP_LOGW(TAG, "%s von fremder Webseite abgelehnt", req->uri);
        return send_text(req, "403 Forbidden", STR(WEB_FOREIGN));
    }
    esp_err_t (*handler)(httpd_req_t *) = req->user_ctx;
    return handler(req);
}

typedef struct
{
    httpd_req_t *req;
    size_t left;      ///< bytes still outstanding
    int64_t deadline; ///< end of the time limit for the whole request body in µs
} body_t;

static body_t body_start(httpd_req_t *req)
{
    return (body_t){ req, req->content_len, esp_timer_get_time() + BODY_TIMEOUT_MS * 1000LL };
}

// Receives the next piece of the request body. Returns the number of bytes, 0 at the end, -1 if the connection is broken or the time limit has expired. While the server waits here, it answers no other request.
static int body_read(body_t *b, char *dst, size_t max)
{
    if (max > b->left)
        max = b->left;
    while (max > 0)
    {
        if (esp_timer_get_time() >= b->deadline)
        {
            ESP_LOGW(TAG, "Anfragetext unvollständig, es fehlen %u von %u Byte", (unsigned)b->left, (unsigned)b->req->content_len);
            return -1;
        }
        int r = httpd_req_recv(b->req, dst, max);
        if (r > 0)
        {
            b->left -= (size_t)r;
            return r;
        }
        if (r != HTTPD_SOCK_ERR_TIMEOUT)
            return -1;
    }
    return 0;
}

// Reads a short request body completely into s_buf, null-terminated. Returns false if the connection is broken or the time limit has expired, the handler then returns ESP_FAIL and the server closes the connection. The text must be shorter than s_buf.
static bool read_body(httpd_req_t *req)
{
    body_t b = body_start(req);
    size_t got = 0;
    int n;
    while ((n = body_read(&b, s_buf + got, sizeof s_buf - 1 - got)) > 0)
        got += (size_t)n;
    s_buf[got] = 0;
    return n == 0;
}

// Reads a line that consists only of a number from 0 to max and moves *p past its line end. The last line may lack it.
static bool take_number(const char **p, uint32_t max, uint32_t *value)
{
    const char *s = *p;
    uint64_t v = 0;
    while (*s >= '0' && *s <= '9')
    {
        v = v * 10 + (uint64_t)(*s++ - '0');
        if (v > max)
            return false;
    }
    if (s == *p || (*s != '\n' && *s != 0))
        return false;
    *p = *s ? s + 1 : s;
    *value = (uint32_t)v;
    return true;
}

// Answers a request to save the station list: with the new revision or with the reason why it did not work.
static esp_err_t send_saved(httpd_req_t *req, esp_err_t e)
{
    char text[96];
    if (e == ESP_OK)
    {
        app_stations_saved();
        snprintf(text, sizeof text, "%u", (unsigned)stations_rev());
        return send_text(req, "200 OK", text);
    }
    stations_error_text(text, sizeof text);
    return send_text(req, e == ESP_ERR_INVALID_ARG ? "400 Bad Request" : e == ESP_ERR_INVALID_STATE ? "409 Conflict"
                                                                                                    : "500 Internal Server Error",
                     text);
}

// Replaces the whole list. The text goes piece by piece from the receiver to flash.
static esp_err_t h_stations_post(httpd_req_t *req)
{
    if (req->content_len > REV_LINE_MAX + STATIONS_TEXT_MAX)
        return send_bad_request(req, WEB_TOO_BIG);
    body_t b = body_start(req);
    size_t got = 0;
    int n = 1;
    while (n > 0 && got < REV_LINE_MAX && !memchr(s_buf, '\n', got))
    {
        n = body_read(&b, s_buf + got, sizeof s_buf - 1 - got);
        if (n < 0)
            return ESP_FAIL;
        got += (size_t)n;
    }
    s_buf[got] = 0;
    const char *p = s_buf;
    uint32_t rev;
    if (!take_number(&p, UINT32_MAX, &rev))
        return send_bad_request(req, WEB_BAD_REQUEST);

    size_t len = got - (size_t)(p - s_buf);
    esp_err_t e = stations_replace_begin(rev, len + b.left);
    while (e == ESP_OK && len + b.left > 0)
    {
        e = stations_replace_add(p, len);
        if (e != ESP_OK)
            break;
        n = body_read(&b, s_buf, sizeof s_buf);
        if (n < 0)
            return ESP_FAIL;
        p = s_buf;
        len = (size_t)n;
    }
    if (e == ESP_OK)
        e = stations_replace_end();
    return send_saved(req, e);
}

static esp_err_t h_order_post(httpd_req_t *req)
{
    if (req->content_len >= sizeof s_buf)
        return send_bad_request(req, WEB_TOO_LONG);
    if (!read_body(req))
        return ESP_FAIL;
    const char *p = s_buf;
    uint32_t rev, slot;
    uint8_t from[STATIONS_MAX];
    bool ok = take_number(&p, UINT32_MAX, &rev);
    for (int i = 0; ok && i < STATIONS_MAX; i++)
    {
        ok = take_number(&p, STATIONS_MAX - 1, &slot);
        if (ok)
            from[i] = (uint8_t)slot;
    }
    if (!ok || p != s_buf + req->content_len)
        return send_bad_request(req, WEB_BAD_REQUEST);
    return send_saved(req, stations_sort(rev, from));
}

static esp_err_t h_station_post(httpd_req_t *req)
{
    if (req->content_len >= sizeof s_buf)
        return send_bad_request(req, WEB_TOO_LONG);
    if (!read_body(req))
        return ESP_FAIL;
    const char *p = s_buf;
    uint32_t rev, slot;
    if (!take_number(&p, UINT32_MAX, &rev) || !take_number(&p, STATIONS_MAX - 1, &slot))
        return send_bad_request(req, WEB_BAD_REQUEST);
    // The remaining lines are the fields of the slot. A tab in them would pass for a field separator and is replaced by a character that the check rejects.
    char *line = s_buf + (p - s_buf);
    size_t len = req->content_len - (size_t)(p - s_buf);
    if (len > 0 && line[len - 1] == '\n')
        len--;
    for (size_t i = 0; i < len; i++)
    {
        if (line[i] == '\t')
        {
            line[i] = '\n';
        }
        else if (line[i] == '\n')
        {
            line[i] = '\t';
        }
    }
    return send_saved(req, stations_put(rev, (int)slot, line, len));
}

static esp_err_t h_cmd(httpd_req_t *req)
{
    char q[64] = "", c[16] = "", vs[16] = "";
    httpd_req_get_url_query_str(req, q, sizeof q);
    httpd_query_key_value(q, "c", c, sizeof c);
    bool has_v = httpd_query_key_value(q, "v", vs, sizeof vs) == ESP_OK;
    int v = atoi(vs);

    if (!strcmp(c, "next"))
        app_post(EV_NEXT, 0);
    else if (!strcmp(c, "prev"))
        app_post(EV_PREV, 0);
    else if (!strcmp(c, "play"))
        app_post(has_v ? EV_PLAY_INDEX : EV_PLAY, v);
    else if (!strcmp(c, "stop"))
        app_post(EV_STOP, 0);
    else if (!strcmp(c, "toggle"))
        app_post(EV_TOGGLE, 0);
    else if (!strcmp(c, "vol") && has_v)
        app_post(EV_VOLUME, v);
    else if (!strcmp(c, "flip"))
        app_post(EV_FLIP, 0);
    else if (!strcmp(c, "bright") && v >= BRIGHTNESS_MIN && v <= BRIGHTNESS_MAX)
        app_post(EV_BRIGHTNESS, v);
    else if (!strcmp(c, "fav") && (!strcmp(vs, "0") || !strcmp(vs, "1")))
        app_post(EV_FAV_ONLY, v);
    else if (!strcmp(c, "restart"))
        app_post(EV_RESTART, 0);
    else if (!strcmp(c, "btscan"))
        app_post(EV_BT_SCAN, 0);
    else if (!strcmp(c, "btsel") && has_v)
        app_post(EV_BT_SELECT, v);
    else if (!strcmp(c, "btforget"))
        app_post(EV_BT_FORGET, 0);
    else if (!strcmp(c, "lang") && has_v)
        app_post(EV_LANGUAGE, vs[0] == 'e' ? 1 : 0);
    else if (!strcmp(c, "setup"))
        app_post(EV_SETUP_START, 0);
    else
        return send_bad_request(req, WEB_BAD_CMD);
    return send_text(req, "200 OK", "ok");
}

static esp_err_t h_bt(httpd_req_t *req)
{
    bt_dev_t d[BT_SCAN_MAX];
    int n = bt_audio_scan_results(d, BT_SCAN_MAX);
    j_reset();
    j_add("{\"scanning\":%s,\"devices\":[", bt_audio_scanning() ? "true" : "false");
    for (int i = 0; i < n; i++)
    {
        j_add("%s{\"name\":", i ? "," : "");
        j_str(d[i].name);
        j_add(",\"rssi\":%d}", d[i].rssi);
    }
    j_add("]}");
    return send_json(req);
}

// Waits until Wi-Fi has got rid of the previous blocks. Unsent data takes up as much as 12 KB during playback, and with less than 12 KB of free memory the audio path pauses.
static void wait_for_heap(void)
{
    int waited = 0;
    size_t avail;
    do
    {
        vTaskDelay(pdMS_TO_TICKS(SHOT_PAUSE_MS));
        waited += SHOT_PAUSE_MS;
        avail = heap_caps_get_free_size(MALLOC_CAP_DEFAULT);
    } while ((avail < SHOT_HEAP_GOOD && waited < SHOT_WAIT_MAX_MS) || (avail < SHOT_HEAP_LOW && waited < SHOT_LOW_MAX_MS));
}

// Screenshot as a BMP with 16 bits per pixel. The response header is written by hand, because the length is known in advance and lets the recipient recognise an incomplete picture.
static esp_err_t h_screenshot(httpd_req_t *req)
{
    enum
    {
        BLOCKS = LCD_HEIGHT / APP_SHOT_ROWS,
        BLOCK_BYTES = APP_SHOT_ROWS * LCD_WIDTH * 2
    };

    _Static_assert(BLOCKS * APP_SHOT_ROWS == LCD_HEIGHT, "Blöcke gehen nicht auf");
    _Static_assert(BLOCK_BYTES <= sizeof s_buf, "Block passt nicht in den Antwortpuffer");

    static const uint8_t bmp_head[] = {
        'B', 'M', LE32(BMP_BYTES), LE32(0), LE32(BMP_HEAD_BYTES),
        LE32(40), LE32(LCD_WIDTH), LE32(LCD_HEIGHT), LE16(1), LE16(16), // image header, 1 plane, 16 bit
        LE32(3), LE32(BMP_DATA_BYTES), LE32(2835), LE32(2835),          // colours through masks, 72 dpi
        LE32(0), LE32(0),
        LE32(0xF800), LE32(0x07E0), LE32(0x001F) // masks for red, green, blue
    };
    _Static_assert(sizeof bmp_head == BMP_HEAD_BYTES, "Kopf der BMP-Datei hat die falsche Länge");

    uint16_t *px = (uint16_t *)s_buf;
    if (!app_screenshot_read(0, px))
        return send_text(req, "503 Service Unavailable", STR(WEB_SHOT_FAILED));

    char head[160];
    int n = snprintf(head, sizeof head, "HTTP/1.1 200 OK\r\nContent-Type: image/bmp\r\nContent-Length: %d\r\n"
                                        "Cache-Control: no-store\r\n\r\n",
                     BMP_BYTES);
    bool ok = send_raw(req, head, (size_t)n) && send_raw(req, bmp_head, sizeof bmp_head);
    for (int block = 0; ok && block < BLOCKS; block++)
    {
        if (block > 0)
        {
            wait_for_heap();
            ok = app_screenshot_read(block, px);
        }
        ok = ok && send_raw(req, px, BLOCK_BYTES);
    }
    if (ok)
        return ESP_OK;
    app_screenshot_end();
    ESP_LOGW(TAG, "Bildschirmfoto nicht vollständig gesendet");
    return ESP_FAIL; // the server closes the connection
}

static esp_err_t h_wifiscan(httpd_req_t *req)
{
    enum
    {
        MAXN = 12
    };

    net_ap_t *aps = calloc(MAXN, sizeof *aps);
    if (!aps)
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, STR(COMMON_NO_MEMORY));
    int n = net_scan(aps, MAXN);
    j_reset();
    j_add("[");
    for (int i = 0; i < n; i++)
    {
        j_add("%s{\"ssid\":", i ? "," : "");
        j_str(aps[i].ssid);
        j_add(",\"rssi\":%d,\"secure\":%s}", aps[i].rssi, aps[i].secure ? "true" : "false");
    }
    j_add("]");
    free(aps);
    return send_json(req);
}

static esp_err_t h_wifi(httpd_req_t *req)
{
    if (req->content_len > WIFI_BODY_MAX)
        return send_bad_request(req, WEB_TOO_LONG);
    esp_err_t e = ESP_FAIL;
    if (read_body(req))
    {
        char *nl = strchr(s_buf, '\n');
        const char *pass = "";
        if (nl)
        {
            *nl = 0;
            pass = nl + 1;
        }
        size_t sl = strlen(s_buf), pl = strlen(pass);
        if (sl == 0 || sl > 32 || pl > 63 || (pl > 0 && pl < 8))
        {
            e = send_bad_request(req, WEB_BAD_WIFI);
        }
        else
        {
            ESP_LOGI(TAG, "neue WLAN-Zugangsdaten für '%s'", s_buf);
            // The connection to the browser breaks as soon as the radio switches networks
            e = send_text(req, "200 OK", "ok");
            vTaskDelay(pdMS_TO_TICKS(WIFI_SWITCH_MS));
            net_try_credentials(s_buf, pass);
        }
    }
    memset(s_buf, 0, WIFI_BODY_MAX); // do not leave the password in memory
    return e;
}

void web_start(void)
{
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.max_uri_handlers = 12;
    cfg.max_open_sockets = 3;
    cfg.lru_purge_enable = true;
    cfg.stack_size = 4096;
    httpd_handle_t srv = NULL;
    if (httpd_start(&srv, &cfg) != ESP_OK)
    {
        ESP_LOGE(TAG, "Webserver startet nicht");
        return;
    }
    static const httpd_uri_t uris[] = {
        { .uri = "/", .method = HTTP_GET, .handler = h_index },
        { .uri = "/api/status", .method = HTTP_GET, .handler = h_status },
        { .uri = "/api/stations", .method = HTTP_GET, .handler = h_stations_get },
        { .uri = "/api/stations", .method = HTTP_POST, .handler = h_post, .user_ctx = h_stations_post },
        { .uri = "/api/stations/order", .method = HTTP_POST, .handler = h_post, .user_ctx = h_order_post },
        { .uri = "/api/station", .method = HTTP_POST, .handler = h_post, .user_ctx = h_station_post },
        { .uri = "/api/cmd", .method = HTTP_POST, .handler = h_post, .user_ctx = h_cmd },
        { .uri = "/api/bt", .method = HTTP_GET, .handler = h_bt },
        { .uri = "/api/screenshot", .method = HTTP_GET, .handler = h_screenshot },
        { .uri = "/api/wifiscan", .method = HTTP_GET, .handler = h_wifiscan },
        { .uri = "/api/wifi", .method = HTTP_POST, .handler = h_post, .user_ctx = h_wifi },
    };
    for (size_t i = 0; i < sizeof uris / sizeof uris[0]; i++)
        httpd_register_uri_handler(srv, &uris[i]);
    ESP_LOGI(TAG, "Weboberfläche bereit");
}

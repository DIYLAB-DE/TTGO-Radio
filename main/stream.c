// Copyright (C) 2026 DIYLAB-DE
// This file is part of TTGO-Radio, licensed under the GNU General Public License version 3, see LICENSE. Additional permissions under section 7 apply, see ADDITIONAL-PERMISSION.md.

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#include "board.h"
#include "stream.h"

#ifdef ESP_PLATFORM
#include "esp_attr.h"
#include "esp_crt_bundle.h"
#include "esp_tls.h"
#else
#define RTC_SLOW_ATTR
#endif

#define URL_MAX       640
#define HOST_MAX      128
#define LINE_MAX_LEN  640
#define RBUF_SIZE     1024
#define META_MAX      512
#define MAX_REDIRECTS 6
#define CONNECT_MS    8000
#define READ_SLICE_MS 500
#define IDLE_LIMIT_MS 12000
#define PLAYLIST_MAX  2048

typedef struct
{
    int fd;
#ifdef ESP_PLATFORM
    esp_tls_t *tls;
#endif
} conn_t;

// Texts of the current connection, needed while connecting and when the title changes. On the ESP32 they are in RTC memory, where one access takes about 0.7 µs.
static RTC_SLOW_ATTR struct
{
    char url[URL_MAX];
    char host[HOST_MAX];
    char line[LINE_MAX_LEN];
    char location[URL_MAX];
    char meta[META_MAX];
} s_txt;

typedef struct
{
    const stream_cb_t *cb;
    conn_t conn;
    uint8_t rbuf[RBUF_SIZE];
    int rpos, rlen;
    // Response headers
    int status;
    bool chunked;
    stream_info_t info;

    // Chunked state
    enum
    {
        CH_SIZE,
        CH_DATA,
        CH_CRLF,
        CH_DONE
    } ch_state;

    uint32_t ch_left;
    bool ch_ext;
    // ICY state
    int audio_left; ///< until the next title block
    int meta_left, meta_len;
    bool meta_pending; ///< the next byte is the length
} sctx_t;

const char *stream_result_text(stream_result_t r)
{
    switch (r)
    {
    case STREAM_EOF: return "Verbindung beendet";
    case STREAM_STOPPED: return "gestoppt";
    case STREAM_ERR_URL: return "Adresse ungültig";
    case STREAM_ERR_DNS: return "Server unbekannt";
    case STREAM_ERR_CONNECT: return "Sender nicht erreichbar";
    case STREAM_ERR_TLS: return "https-Fehler";
    case STREAM_ERR_HTTP: return "Sender lehnt ab";
    case STREAM_ERR_REDIRECT: return "zu viele Umleitungen";
    case STREAM_ERR_FORMAT: return "Format nicht unterstützt";
    case STREAM_ERR_TIMEOUT: return "keine Daten";
    case STREAM_ERR_MEMORY: return "Speicher knapp";
    }
    return "Fehler";
}

static bool stop_requested(sctx_t *s)
{
    return s->cb->should_stop && s->cb->should_stop(s->cb->ctx);
}

// ===================================================================
// Connection
// ===================================================================

static void conn_close(conn_t *c)
{
#ifdef ESP_PLATFORM
    if (c->tls)
    {
        esp_tls_conn_destroy(c->tls);
        c->tls = NULL;
        c->fd = -1;
        return;
    }
#endif
    if (c->fd >= 0)
    {
        close(c->fd);
        c->fd = -1;
    }
}

static void set_timeouts(int fd)
{
    struct timeval rtv = { .tv_sec = 0, .tv_usec = READ_SLICE_MS * 1000 };
    struct timeval stv = { .tv_sec = 5, .tv_usec = 0 };
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &rtv, sizeof rtv);
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &stv, sizeof stv);
}

static stream_result_t conn_open_plain(sctx_t *s, const char *host, int port)
{
    char portstr[8];
    struct addrinfo hints = { .ai_family = AF_INET, .ai_socktype = SOCK_STREAM };
    struct addrinfo *ai = NULL;
    snprintf(portstr, sizeof portstr, "%d", port);
    if (getaddrinfo(host, portstr, &hints, &ai) != 0 || !ai)
        return STREAM_ERR_DNS;
    int fd = socket(ai->ai_family, ai->ai_socktype, 0);
    if (fd < 0)
    {
        freeaddrinfo(ai);
        return STREAM_ERR_MEMORY;
    }
    int flags = fcntl(fd, F_GETFL, 0);
    fcntl(fd, F_SETFL, flags | O_NONBLOCK);
    int r = connect(fd, ai->ai_addr, ai->ai_addrlen);
    freeaddrinfo(ai);
    if (r < 0 && errno != EINPROGRESS)
    {
        close(fd);
        return STREAM_ERR_CONNECT;
    }
    stream_result_t res = STREAM_ERR_CONNECT;
    for (int waited = 0; waited < CONNECT_MS; waited += 250)
    {
        if (stop_requested(s))
        {
            res = STREAM_STOPPED;
            break;
        }
        fd_set wset;
        FD_ZERO(&wset);
        FD_SET(fd, &wset);
        struct timeval tv = { .tv_sec = 0, .tv_usec = 250 * 1000 };
        if (select(fd + 1, NULL, &wset, NULL, &tv) > 0)
        {
            int err = 0;
            socklen_t len = sizeof err;
            getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &len);
            res = err ? STREAM_ERR_CONNECT : STREAM_EOF; // EOF stands for "connected" here
            break;
        }
    }
    if (res != STREAM_EOF)
    {
        close(fd);
        return res;
    }
    fcntl(fd, F_SETFL, flags);
    set_timeouts(fd);
    s->conn.fd = fd;
    return STREAM_EOF;
}

static stream_result_t conn_open(sctx_t *s, bool tls, const char *host, int port)
{
    s->conn.fd = -1;
    if (!tls)
        return conn_open_plain(s, host, port);
#ifdef ESP_PLATFORM
    esp_tls_cfg_t cfg = {
        .crt_bundle_attach = esp_crt_bundle_attach,
        .timeout_ms = CONNECT_MS,
    };
    esp_tls_t *t = esp_tls_init();
    if (!t)
        return STREAM_ERR_MEMORY;
    if (esp_tls_conn_new_sync(host, (int)strlen(host), port, &cfg, t) != 1)
    {
        esp_tls_conn_destroy(t);
        return STREAM_ERR_TLS;
    }
    int fd = -1;
    esp_tls_get_conn_sockfd(t, &fd);
    if (fd >= 0)
        set_timeouts(fd);
    s->conn.tls = t;
    s->conn.fd = fd;
    return STREAM_EOF;
#else
    (void)host;
    (void)port;
    return STREAM_ERR_TLS;
#endif
}

// >0 bytes, 0 = end, -1 = error, -2 = no data at the moment (time slice expired)
static int conn_read(conn_t *c, void *buf, size_t len)
{
#ifdef ESP_PLATFORM
    if (c->tls)
    {
        int r = (int)esp_tls_conn_read(c->tls, buf, len);
        if (r > 0)
            return r;
        if (r == 0)
            return 0;
        if (r == ESP_TLS_ERR_SSL_WANT_READ || r == ESP_TLS_ERR_SSL_WANT_WRITE ||
            r == ESP_TLS_ERR_SSL_TIMEOUT)
        {
            return -2;
        }
        return -1;
    }
#endif
    int r = (int)recv(c->fd, buf, len, 0);
    if (r >= 0)
        return r;
    return (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) ? -2 : -1;
}

static bool conn_write_all(conn_t *c, const char *data, size_t len)
{
    while (len > 0)
    {
        int r;
#ifdef ESP_PLATFORM
        if (c->tls)
        {
            r = (int)esp_tls_conn_write(c->tls, data, len);
        }
        else
#endif
        {
            r = (int)send(c->fd, data, len, 0);
        }
        if (r <= 0)
            return false;
        data += r;
        len -= (size_t)r;
    }
    return true;
}

// Fills the read buffer. Returns the number of bytes, 0 at the end, -1 on an error, -3 if a stop was requested, -4 after IDLE_LIMIT_MS without data.
static int fill(sctx_t *s)
{
    int idle = 0;
    for (;;)
    {
        if (stop_requested(s))
            return -3;
        int r = conn_read(&s->conn, s->rbuf, RBUF_SIZE);
        if (r > 0)
        {
            s->rpos = 0;
            s->rlen = r;
            return r;
        }
        if (r != -2)
            return r;
        idle += READ_SLICE_MS;
        if (idle >= IDLE_LIMIT_MS)
            return -4;
    }
}

// Reads a line without its line end. Returns the length, or <0 on an error or at the end.
static int read_line(sctx_t *s, char *out, int max)
{
    int n = 0;
    for (;;)
    {
        if (s->rpos >= s->rlen)
        {
            int r = fill(s);
            if (r <= 0)
                return r == 0 ? -1 : r;
        }
        char c = (char)s->rbuf[s->rpos++];
        if (c == '\n')
            break;
        if (c != '\r' && n < max - 1)
            out[n++] = c;
    }
    out[n] = 0;
    return n;
}

// ===================================================================
// URL / headers
// ===================================================================

static bool parse_url(const char *url, bool *tls, char *host, size_t host_max, int *port,
                      const char **path)
{
    const char *p;
    if (strncasecmp(url, "http://", 7) == 0)
    {
        *tls = false;
        *port = 80;
        p = url + 7;
    }
    else if (strncasecmp(url, "https://", 8) == 0)
    {
        *tls = true;
        *port = 443;
        p = url + 8;
    }
    else
    {
        return false;
    }
    const char *e = p;
    while (*e && *e != '/' && *e != '?' && *e != ':')
        e++;
    size_t hl = (size_t)(e - p);
    if (hl == 0 || hl >= host_max)
        return false;
    memcpy(host, p, hl);
    host[hl] = 0;
    if (*e == ':')
    {
        *port = atoi(e + 1);
        while (*e && *e != '/' && *e != '?')
            e++;
        if (*port <= 0 || *port > 65535)
            return false;
    }
    *path = e; // empty, "/..." or "?..."
    return true;
}

static const char *header_value(const char *line, const char *name)
{
    size_t n = strlen(name);
    if (strncasecmp(line, name, n) != 0 || line[n] != ':')
        return NULL;
    const char *v = line + n + 1;
    while (*v == ' ' || *v == '\t')
        v++;
    return v;
}

static void copy_str(char *dst, size_t max, const char *src)
{
    size_t n = strlen(src);
    while (n > 0 && (src[n - 1] == ' ' || src[n - 1] == '\t'))
        n--;
    if (n >= max)
    {
        n = max - 1;
        // Cut in front of a UTF-8 character that no longer fits as a whole
        while (n > 0 && ((unsigned char)src[n] & 0xC0) == 0x80)
            n--;
    }
    memcpy(dst, src, n);
    dst[n] = 0;
}

static bool contains_ci(const char *hay, const char *needle)
{
    size_t n = strlen(needle);
    for (; *hay; hay++)
    {
        if (strncasecmp(hay, needle, n) == 0)
        {
            return true;
        }
    }
    return false;
}

bool stream_is_mp3(const char *ct)
{
    static const char *const other[] = { "aac", "ogg", "opus", "flac", "wav", "video", "text/", "html" };
    for (size_t i = 0; i < sizeof other / sizeof other[0]; i++)
    {
        if (contains_ci(ct, other[i]))
        {
            return false;
        }
    }
    return true;
}

// Replaces the address in s_txt.url with the target of a redirect. Keeps the part of the current address that the target leaves out: scheme, host or directory.
static bool apply_location(const char *loc)
{
    size_t keep = 0;
    if (strncasecmp(loc, "http://", 7) != 0 && strncasecmp(loc, "https://", 8) != 0)
    {
        const char *host = strstr(s_txt.url, "://") + 3;
        const char *path = host + strcspn(host, "/?");
        if (loc[0] == '/' && loc[1] == '/')
        {
            keep = (size_t)(host - 2 - s_txt.url);
        }
        else if (loc[0] == '/')
        {
            keep = (size_t)(path - s_txt.url);
        }
        else
        {
            const char *end = path + strcspn(path, "?");
            while (end > path && end[-1] != '/')
                end--;
            // Without a path in the current address there is no directory whose slash could be kept
            if (end == path)
                return false;
            keep = (size_t)(end - s_txt.url);
        }
    }
    if (keep + strlen(loc) >= URL_MAX)
        return false;
    strcpy(s_txt.url + keep, loc);
    return true;
}

static bool path_ends_with(const char *url, const char *ext)
{
    const char *q = strchr(url, '?');
    size_t len = q ? (size_t)(q - url) : strlen(url);
    size_t el = strlen(ext);
    return len >= el && strncasecmp(url + len - el, ext, el) == 0;
}

// ===================================================================
// ICY titles
// ===================================================================

static void handle_meta(sctx_t *s)
{
    s_txt.meta[s->meta_len < META_MAX ? s->meta_len : META_MAX - 1] = 0;
    char *t = strstr(s_txt.meta, "StreamTitle='");
    if (!t || !s->cb->on_title)
        return;
    t += 13;
    // The end is "';" before the next key or the end of the block - titles may contain '
    char *end = NULL;
    for (char *p = t; (p = strstr(p, "';")) != NULL; p += 2)
    {
        const char *q = p + 2;
        const char *k = q;
        while (isalpha((unsigned char)*k))
            k++;
        if (*q == 0 || (k > q && *k == '='))
        {
            end = p;
            break;
        }
    }
    if (!end)
    {
        size_t n = strlen(t);
        end = (n && t[n - 1] == '\'') ? t + n - 1 : t + n;
    }
    *end = 0;
    s->cb->on_title(s->cb->ctx, t);
}

// Splits the payload into audio and title blocks. false = aborted by the recipient.
static bool demux(sctx_t *s, const uint8_t *d, size_t len)
{
    if (s->info.metaint <= 0)
        return s->cb->on_audio(s->cb->ctx, d, len);
    while (len > 0)
    {
        if (s->meta_pending)
        {
            s->meta_left = (*d) * 16;
            s->meta_len = 0;
            s->meta_pending = false;
            d++;
            len--;
            if (s->meta_left == 0)
                s->audio_left = s->info.metaint;
        }
        else if (s->meta_left > 0)
        {
            size_t k = len < (size_t)s->meta_left ? len : (size_t)s->meta_left;
            for (size_t i = 0; i < k; i++)
            {
                if (s->meta_len < META_MAX - 1)
                {
                    s_txt.meta[s->meta_len++] = (char)d[i];
                }
            }
            d += k;
            len -= k;
            s->meta_left -= (int)k;
            if (s->meta_left == 0)
            {
                handle_meta(s);
                s->audio_left = s->info.metaint;
            }
        }
        else
        {
            size_t k = len < (size_t)s->audio_left ? len : (size_t)s->audio_left;
            if (!s->cb->on_audio(s->cb->ctx, d, k))
                return false;
            d += k;
            len -= k;
            s->audio_left -= (int)k;
            if (s->audio_left == 0)
                s->meta_pending = true;
        }
    }
    return true;
}

// Removes the "chunked" framing. false = aborted, *done = regular end of the stream.
static bool dechunk(sctx_t *s, const uint8_t *d, size_t len, bool *done)
{
    if (!s->chunked)
        return demux(s, d, len);
    while (len > 0 && s->ch_state != CH_DONE)
    {
        switch (s->ch_state)
        {
        case CH_SIZE:
        {
            uint8_t c = *d++;
            len--;
            if (c == '\n')
            {
                s->ch_ext = false;
                s->ch_state = s->ch_left ? CH_DATA : CH_DONE;
            }
            else if (c == ';')
            {
                s->ch_ext = true;
            }
            else if (!s->ch_ext && isxdigit(c))
            {
                s->ch_left = s->ch_left * 16 + (uint32_t)(isdigit(c) ? c - '0' : (tolower(c) - 'a' + 10));
            }
            break;
        }
        case CH_DATA:
        {
            size_t k = len < s->ch_left ? len : s->ch_left;
            if (!demux(s, d, k))
                return false;
            d += k;
            len -= k;
            s->ch_left -= (uint32_t)k;
            if (s->ch_left == 0)
                s->ch_state = CH_CRLF;
            break;
        }
        case CH_CRLF:
            if (*d == '\n')
                s->ch_state = CH_SIZE;
            d++;
            len--;
            break;
        default:
            break;
        }
    }
    if (s->ch_state == CH_DONE)
        *done = true;
    return true;
}

// Reads a playlist and looks for the first stream address.
static stream_result_t follow_playlist(sctx_t *s)
{
    char *pl = malloc(PLAYLIST_MAX);
    if (!pl)
        return STREAM_ERR_MEMORY;
    int n = 0;
    while (n < PLAYLIST_MAX - 1)
    {
        if (s->rpos >= s->rlen)
        {
            if (fill(s) <= 0)
            {
                break;
            }
        }
        int k = s->rlen - s->rpos;
        if (k > PLAYLIST_MAX - 1 - n)
            k = PLAYLIST_MAX - 1 - n;
        memcpy(pl + n, s->rbuf + s->rpos, (size_t)k);
        s->rpos += k;
        n += k;
    }
    pl[n] = 0;
    stream_result_t res = STREAM_ERR_FORMAT;
    // HLS is not supported
    if (!strstr(pl, "#EXT-X-"))
    {
        for (char *p = pl; *p; p++)
        {
            // Comment lines may carry other addresses, for example the logo of the station
            if (*p == '#' && (p == pl || p[-1] == '\n' || p[-1] == '\r'))
            {
                p += strcspn(p, "\r\n");
                if (!*p)
                    break;
            }
            if (strncasecmp(p, "http://", 7) == 0 || strncasecmp(p, "https://", 8) == 0)
            {
                char *e = p;
                while (*e && !isspace((unsigned char)*e) && *e != '"' && *e != '<')
                    e++;
                if ((size_t)(e - p) < URL_MAX)
                {
                    memcpy(s_txt.url, p, (size_t)(e - p));
                    s_txt.url[e - p] = 0;
                    res = STREAM_EOF; // = continue with the new address
                }
                break;
            }
        }
    }
    free(pl);
    return res;
}

stream_result_t stream_run(const char *url, const stream_cb_t *cb, int *http_status)
{
    if (http_status)
        *http_status = 0;
    if (strlen(url) >= URL_MAX)
        return STREAM_ERR_URL;
    sctx_t *s = calloc(1, sizeof *s);
    if (!s)
        return STREAM_ERR_MEMORY;
    memset(&s_txt, 0, sizeof s_txt);
    s->cb = cb;
    s->conn.fd = -1;
    strcpy(s_txt.url, url);
    stream_result_t res = STREAM_ERR_REDIRECT;

    for (int hop = 0; hop < MAX_REDIRECTS; hop++)
    {
        bool tls;
        int port;
        const char *path;
        s_txt.url[strcspn(s_txt.url, "#")] = 0; // the part after # is not sent to the server
        if (!parse_url(s_txt.url, &tls, s_txt.host, sizeof s_txt.host, &port, &path))
        {
            res = STREAM_ERR_URL;
            break;
        }
        res = conn_open(s, tls, s_txt.host, port);
        if (res != STREAM_EOF)
            break;
        // Request
        char *req = s_txt.line;
        int rl = snprintf(req, LINE_MAX_LEN, "GET %s%s HTTP/1.1\r\nHost: %s",
                          path[0] == '/' ? "" : "/", path, s_txt.host);
        if (rl > 0 && rl < LINE_MAX_LEN && port != (tls ? 443 : 80))
            rl += snprintf(req + rl, (size_t)(LINE_MAX_LEN - rl), ":%d", port);
        static const char tail[] =
            "\r\nUser-Agent: " APP_NAME "/" APP_VERSION "\r\nAccept: */*\r\nIcy-MetaData: 1\r\nConnection: close\r\n\r\n";
        if (rl <= 0 || rl >= LINE_MAX_LEN || !conn_write_all(&s->conn, req, (size_t)rl) ||
            !conn_write_all(&s->conn, tail, sizeof tail - 1))
        {
            res = STREAM_ERR_CONNECT;
            break;
        }
        // Response: status line + headers
        s->rpos = s->rlen = 0;
        s->status = 0;
        s->chunked = false;
        s_txt.location[0] = 0;
        memset(&s->info, 0, sizeof s->info);
        int n = read_line(s, s_txt.line, LINE_MAX_LEN);
        if (n < 0)
        {
            res = (n == -3) ? STREAM_STOPPED : (n == -4) ? STREAM_ERR_TIMEOUT
                                                         : STREAM_ERR_CONNECT;
            break;
        }
        const char *sp = strchr(s_txt.line, ' ');
        s->status = sp ? atoi(sp + 1) : 0;
        while ((n = read_line(s, s_txt.line, LINE_MAX_LEN)) > 0)
        {
            const char *v;
            if ((v = header_value(s_txt.line, "content-type")) != NULL)
            {
                copy_str(s->info.content_type, sizeof s->info.content_type, v);
            }
            else if ((v = header_value(s_txt.line, "location")) != NULL)
            {
                copy_str(s_txt.location, sizeof s_txt.location, v);
                if (strlen(v) >= sizeof s_txt.location)
                    s_txt.location[0] = 0; // a truncated address would be useless
            }
            else if ((v = header_value(s_txt.line, "icy-metaint")) != NULL)
            {
                s->info.metaint = atoi(v);
            }
            else if ((v = header_value(s_txt.line, "icy-br")) != NULL)
            {
                s->info.icy_br = atoi(v);
            }
            else if ((v = header_value(s_txt.line, "icy-name")) != NULL)
            {
                copy_str(s->info.icy_name, sizeof s->info.icy_name, v);
            }
            else if ((v = header_value(s_txt.line, "transfer-encoding")) != NULL)
            {
                s->chunked = contains_ci(v, "chunked");
            }
        }
        if (n < 0)
        {
            res = (n == -3) ? STREAM_STOPPED : (n == -4) ? STREAM_ERR_TIMEOUT
                                                         : STREAM_ERR_CONNECT;
            break;
        }
        if (http_status)
            *http_status = s->status;
        if (s->status >= 300 && s->status < 400 && s_txt.location[0])
        {
            conn_close(&s->conn);
            if (!apply_location(s_txt.location))
            {
                res = STREAM_ERR_URL;
                break;
            }
            res = STREAM_ERR_REDIRECT;
            continue;
        }
        if (s->status != 200 && s->status != 206)
        {
            res = STREAM_ERR_HTTP;
            break;
        }
        const char *ct = s->info.content_type;
        // The playlist type "audio/mpegurl" also contains "audio/mpeg", so the extension only counts when the type names neither a playlist nor audio
        bool playlist = contains_ci(ct, "mpegurl") || contains_ci(ct, "scpls") || contains_ci(ct, "pls+xml");
        if (!playlist && !contains_ci(ct, "audio/mpeg") && !contains_ci(ct, "audio/aac"))
        {
            playlist = path_ends_with(s_txt.url, ".m3u") || path_ends_with(s_txt.url, ".m3u8") ||
                       path_ends_with(s_txt.url, ".pls");
        }
        if (playlist)
        {
            // Playlists are small and practically never arrive "chunked" with titles
            res = follow_playlist(s);
            conn_close(&s->conn);
            if (res != STREAM_EOF)
                break;
            res = STREAM_ERR_REDIRECT;
            continue;
        }
        if (cb->on_info && !cb->on_info(cb->ctx, &s->info))
        {
            res = STREAM_ERR_FORMAT;
            break;
        }
        // Payload
        s->ch_state = CH_SIZE;
        s->ch_left = 0;
        s->ch_ext = false;
        s->audio_left = s->info.metaint;
        s->meta_left = 0;
        s->meta_pending = false;
        res = STREAM_EOF;
        bool done = false;
        while (!done)
        {
            if (s->rpos >= s->rlen)
            {
                int r = fill(s);
                if (r <= 0)
                {
                    res = (r == 0) ? STREAM_EOF : (r == -3) ? STREAM_STOPPED
                                              : (r == -4)   ? STREAM_ERR_TIMEOUT
                                                            : STREAM_EOF;
                    break;
                }
            }
            int k = s->rlen - s->rpos;
            const uint8_t *d = s->rbuf + s->rpos;
            s->rpos = s->rlen;
            if (!dechunk(s, d, (size_t)k, &done))
            {
                res = STREAM_STOPPED;
                break;
            }
        }
        break;
    }
    conn_close(&s->conn);
    free(s);
    return res;
}

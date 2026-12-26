// Copyright (C) 2026 DIYLAB-DE
// This file is part of TTGO-Radio, licensed under the GNU General Public License version 3, see LICENSE. Additional permissions under section 7 apply, see ADDITIONAL-PERMISSION.md.

#ifndef STREAM_H
#define STREAM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// HTTP/ICY stream client for internet radio. Handles redirects, playlists (.m3u, .pls), "chunked", ICY titles and https (ESP32 only). Platform-neutral on BSD sockets, also runs in the PC test tools/streamtest.

/**
 * @brief Details of the station from the response headers
 */
typedef struct
{
    char content_type[40]; ///< content type announced by the station
    char icy_name[64];     ///< station name announced by the station
    int icy_br;            ///< kbit/s announced by the station, 0 = unknown
    int metaint;           ///< distance between title blocks in bytes, 0 = no titles
} stream_info_t;

/**
 * @brief Callbacks of the stream client
 */
typedef struct
{
    bool (*on_audio)(void *ctx, const uint8_t *data, size_t len); ///< audio data, may block, false = abort
    void (*on_title)(void *ctx, const char *title);               ///< new title (ICY StreamTitle), may be empty
    bool (*on_info)(void *ctx, const stream_info_t *info);        ///< once after the headers and before the audio data, false = abort because of an unsuitable format
    bool (*should_stop)(void *ctx);                               ///< asked at regular intervals, true = stop at once
    void *ctx;                                                    ///< passed on to all callbacks
} stream_cb_t;

/**
 * @brief Reason why `stream_run()` returns
 */
typedef enum
{
    STREAM_EOF,          ///< connection closed by the server or lost while receiving
    STREAM_STOPPED,      ///< aborted by should_stop or on_audio
    STREAM_ERR_URL,      ///< address not usable
    STREAM_ERR_DNS,      ///< server name could not be resolved
    STREAM_ERR_CONNECT,  ///< connection not established
    STREAM_ERR_TLS,      ///< https connection failed
    STREAM_ERR_HTTP,     ///< the server reports an error, *http_status holds the code
    STREAM_ERR_REDIRECT, ///< too many redirects
    STREAM_ERR_FORMAT,   ///< no playable format, for example HLS or rejected by on_info
    STREAM_ERR_TIMEOUT,  ///< no data for too long
    STREAM_ERR_MEMORY,   ///< not enough memory
} stream_result_t;

/**
 * @brief Fetches a stream and distributes it to the callbacks
 * @param url Address of the stream or of a playlist
 * @param cb Callbacks
 * @param http_status Destination for the HTTP status of the last response, may be NULL
 * @return Reason for the end
 *
 * Returns only when the stream ends, an error occurs or a callback aborts. Must not run more than once at a time, the texts of the connection are in static memory.
 */
stream_result_t stream_run(const char *url, const stream_cb_t *cb, int *http_status);

/**
 * @brief Returns a short text for a result, meant for the log
 */
const char *stream_result_text(stream_result_t r);

/**
 * @brief Checks whether a content type is compatible with MP3
 * @param content_type Content type announced by the station
 * @return true for MP3 and for anything that does not say otherwise, because some servers report nonsense
 */
bool stream_is_mp3(const char *content_type);

#endif // STREAM_H

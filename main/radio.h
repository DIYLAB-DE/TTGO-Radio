// Copyright (C) 2026 DIYLAB-DE
// This file is part of TTGO-Radio, licensed under the GNU General Public License version 3, see LICENSE. Additional permissions under section 7 apply, see ADDITIONAL-PERMISSION.md.

#ifndef RADIO_H
#define RADIO_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Radio pipeline: fetch the stream, buffer it, decode MP3, provide PCM for Bluetooth

/**
 * @brief Playback state
 */
typedef enum
{
    RADIO_STATE_STOPPED,    ///< stopped
    RADIO_STATE_CONNECTING, ///< connecting to the station
    RADIO_STATE_BUFFERING,  ///< filling the buffer before playback
    RADIO_STATE_PLAYING,    ///< audio is playing
    RADIO_STATE_ERROR       ///< error, a new attempt follows after a delay
} radio_state_t;

/**
 * @brief Snapshot of the playback
 */
typedef struct
{
    radio_state_t state; ///< playback state
    char title[128];     ///< current title as sent by the station (UTF-8)
    char name[64];       ///< station name as sent by the station
    char error[48];      ///< error text in the selected language, "" without an error
    int bitrate_kbps;    ///< bitrate in kbit/s
    int sample_rate;     ///< sample rate of the station in Hz
    int channels;        ///< channels of the station
    int buf_pct;         ///< fill level of the stream buffer in per cent
    uint32_t frames;     ///< decoded MP3 frames
    uint32_t dec_errors; ///< damaged MP3 frames
    uint32_t rebuffers;  ///< number of times playback had to rebuffer
    uint32_t pcm_gaps;   ///< audible gaps
} radio_status_t;

/**
 * @brief Allocates the buffers and starts the tasks of the pipeline
 *
 * Call it early during start-up, while the free memory is still contiguous.
 */
void radio_init(void);

/**
 * @brief Plays a station
 * @param url Address of the stream or of a playlist (.m3u, .pls)
 *
 * Replaces a station that is already playing.
 */
void radio_play(const char *url);

/**
 * @brief Stops playback and disconnects from the station
 */
void radio_stop(void);

/**
 * @brief Sets the volume
 * @param step Step from 0 to `VOLUME_MAX`
 */
void radio_set_volume(int step);

/**
 * @brief Copies the snapshot of the playback
 * @param st Destination
 */
void radio_get_status(radio_status_t *st);

/**
 * @brief Fetches the peak values of the audio decoded since the last call
 * @param peak Destination for left and right, 0 to 32768
 *
 * Measured before the radio applies its volume. The audio reaches the speaker only later. Never blocks. For a single consumer only, every call resets the values.
 */
void radio_take_peaks(uint16_t peak[2]);

/**
 * @brief Fetches decoded PCM for the Bluetooth side
 * @param dst Destination
 * @param len Requested bytes
 * @return Delivered bytes
 *
 * Never blocks.
 */
size_t radio_pcm_read(uint8_t *dst, size_t len);

#endif // RADIO_H

// Copyright (C) 2026 DIYLAB-DE
// This file is part of TTGO-Radio, licensed under the GNU General Public License version 3, see LICENSE. Additional permissions under section 7 apply, see ADDITIONAL-PERMISSION.md.

#ifndef DECODER_H
#define DECODER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// MP3 decoder (Helix) with volume control and conversion to 44.1 kHz stereo, the format of the Bluetooth link (SBC). Platform-neutral, also runs in the PC test tools/streamtest.

#define DEC_OUT_RATE 44100 ///< output sample rate in Hz

/**
 * @brief Receives decoded PCM
 * @param ctx Pointer the caller passed to `dec_feed()`
 * @param stereo Samples, 16 bit, stereo, 44.1 kHz
 * @param frames Number of stereo pairs
 * @return false aborts decoding
 */
typedef bool (*dec_out_fn)(void *ctx, const int16_t *stereo, int frames);

/**
 * @brief Figures of the current stream
 */
typedef struct
{
    int sample_rate;  ///< sample rate of the station in Hz
    int channels;     ///< channels of the station
    int bitrate_kbps; ///< bitrate of the most recently decoded frame
    uint32_t frames;  ///< decoded MP3 frames
    uint32_t errors;  ///< damaged frames
} dec_stats_t;

/**
 * @brief Allocates the decoder
 * @return false if there is not enough memory
 *
 * Allocates about 31 KB. A decoder that is already open is closed first.
 */
bool dec_open(void);

/**
 * @brief Releases the decoder and its memory
 */
void dec_close(void);

/**
 * @brief Sets the volume
 * @param step Volume step, 0 is mute
 * @param max Highest step, equals full volume
 */
void dec_set_volume(int step, int max);

/**
 * @brief Accepts MP3 data and delivers decoded blocks
 * @param data MP3 data, split at any position
 * @param len Number of bytes
 * @param out Called for every decoded block
 * @param ctx Pointer that is passed on to `out`
 * @return false if `out` has aborted
 */
bool dec_feed(const uint8_t *data, size_t len, dec_out_fn out, void *ctx);

/**
 * @brief Copies the figures of the current stream
 * @param st Destination
 */
void dec_get_stats(dec_stats_t *st);

/**
 * @brief Fetches the peak values of the audio decoded since the last call
 * @param peak Destination for left and right, 0 to 32768
 *
 * Measured before the volume is applied. Both values are 0 if there is no new audio. May be called from a task other than the one running `dec_feed()` and never blocks.
 */
void dec_take_peaks(uint16_t peak[2]);

#endif // DECODER_H

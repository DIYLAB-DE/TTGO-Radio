// Copyright (C) 2026 DIYLAB-DE
// This file is part of TTGO-Radio, licensed under the GNU General Public License version 3, see LICENSE. Additional permissions under section 7 apply, see ADDITIONAL-PERMISSION.md.

#include <math.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#include "decoder.h"
#include "mp3dec.h"

#define IN_SIZE     2048                        ///< largest MP3 frame: 1441 bytes
#define PCM_SAMPLES (MAX_NGRAN * MAX_NSAMP * 2) ///< 2304
#define RS_CHUNK    256                         ///< output frames per block when converting the sample rate

static HMP3Decoder s_h;
static uint8_t *s_in;
static int s_in_len;
static int16_t *s_pcm;
static volatile int s_gain = 32768; ///< Q15
static dec_stats_t s_stats;
static _Atomic uint32_t s_peaks; ///< peak values since the last query, left in the lower and right in the upper 16 bits

// Sample rate converter (linear interpolation)
static uint32_t s_rs_pos; ///< 16.16, relative to the current block
static int16_t s_rs_prev[2];
static int s_rs_rate;

bool dec_open(void)
{
    dec_close();
    s_h = MP3InitDecoder();
    s_in = malloc(IN_SIZE);
    s_pcm = malloc(PCM_SAMPLES * sizeof(int16_t));
    if (!s_h || !s_in || !s_pcm)
    {
        dec_close();
        return false;
    }
    s_in_len = 0;
    s_rs_pos = 0;
    s_rs_prev[0] = s_rs_prev[1] = 0;
    s_rs_rate = 0;
    s_peaks = 0;
    memset(&s_stats, 0, sizeof s_stats);
    return true;
}

void dec_close(void)
{
    if (s_h)
    {
        MP3FreeDecoder(s_h);
        s_h = NULL;
    }
    free(s_in);
    free(s_pcm);
    s_in = NULL;
    s_pcm = NULL;
    s_in_len = 0;
}

// Gain for a volume step in Q15, 32768 equals 1.0. Step 0 is mute.
static int gain_q15(int step, int max)
{
    if (step <= 0 || max <= 0)
        return 0;
    if (step >= max)
        return 32768;
    // even dB steps, lowest step -40 dB
    float db = -42.0f * (1.0f - (float)step / (float)max);
    return (int)(32768.0f * powf(10.0f, db / 20.0f));
}

void dec_set_volume(int step, int max)
{
    s_gain = gain_q15(step, max);
}

void dec_get_stats(dec_stats_t *st)
{
    *st = s_stats;
}

void dec_take_peaks(uint16_t peak[2])
{
    uint32_t p = atomic_exchange(&s_peaks, 0);
    peak[0] = (uint16_t)p;
    peak[1] = (uint16_t)(p >> 16);
}

// Includes n stereo frames from s_pcm in the peak values.
static void note_peaks(int n)
{
    int l = 0, r = 0;
    for (int i = 0; i < n; i++)
    {
        int a = abs(s_pcm[i * 2]), b = abs(s_pcm[i * 2 + 1]);
        if (a > l)
            l = a;
        if (b > r)
            r = b;
    }
    // dec_take_peaks() can fetch the values between reading and writing, the comparison then starts again from 0
    uint32_t old = atomic_load(&s_peaks), sum;
    do
    {
        uint32_t old_l = old & 0xFFFF, old_r = old >> 16;
        sum = ((uint32_t)l > old_l ? (uint32_t)l : old_l) | ((uint32_t)r > old_r ? (uint32_t)r : old_r) << 16;
    } while (!atomic_compare_exchange_weak(&s_peaks, &old, sum));
}

// s_pcm holds n stereo frames with the sample rate rate.
static bool emit(int n, int rate, dec_out_fn out, void *ctx)
{
    note_peaks(n); // before the volume, which is applied to s_pcm next
    int gain = s_gain;
    if (gain != 32768)
    {
        for (int i = 0; i < n * 2; i++)
        {
            s_pcm[i] = (int16_t)((s_pcm[i] * gain) >> 15);
        }
    }
    if (rate == DEC_OUT_RATE)
        return out(ctx, s_pcm, n);
    if (rate != s_rs_rate)
    {
        s_rs_rate = rate;
        s_rs_pos = 0;
        s_rs_prev[0] = s_pcm[0];
        s_rs_prev[1] = s_pcm[1];
    }
    // virtual sequence v[0] = last value of the previous block, v[k] = block[k-1]
    uint32_t step = (uint32_t)(((uint64_t)rate << 16) / DEC_OUT_RATE);
    int16_t tmp[RS_CHUNK * 2];
    int k = 0;
    while ((int)(s_rs_pos >> 16) < n)
    {
        int i = (int)(s_rs_pos >> 16);
        int frac = (int)((s_rs_pos & 0xFFFF) >> 1); // 15 bit: (b - a) * frac fits into 32 bits
        for (int ch = 0; ch < 2; ch++)
        {
            int a = i ? s_pcm[(i - 1) * 2 + ch] : s_rs_prev[ch];
            int b = s_pcm[i * 2 + ch];
            tmp[k * 2 + ch] = (int16_t)(a + (((b - a) * frac) >> 15));
        }
        s_rs_pos += step;
        if (++k == RS_CHUNK)
        {
            if (!out(ctx, tmp, k))
                return false;
            k = 0;
        }
    }
    s_rs_pos -= (uint32_t)n << 16;
    s_rs_prev[0] = s_pcm[(n - 1) * 2];
    s_rs_prev[1] = s_pcm[(n - 1) * 2 + 1];
    return k ? out(ctx, tmp, k) : true;
}

static void drop(int n)
{
    s_in_len -= n;
    memmove(s_in, s_in + n, (size_t)s_in_len);
}

// Decodes whatever is complete in the input buffer.
static bool decode_available(dec_out_fn out, void *ctx)
{
    for (;;)
    {
        int off = MP3FindSyncWord(s_in, s_in_len);
        if (off < 0)
        {
            // the last byte could be half a sync word
            if (s_in_len > 1)
            {
                s_in[0] = s_in[s_in_len - 1];
                s_in_len = 1;
            }
            return true;
        }
        if (off > 0)
            drop(off);
        if (s_in_len < 4)
            return true;
        MP3FrameInfo fi;
        // A header without a bitrate ("free format") must not reach MP3Decode(): Helix derives the frame length from the next header, keeps the result for all later frames even if it found none, and then copies beyond its buffer. Data in the middle of a frame can look like such a header.
        bool free_format = (s_in[2] & 0xF0) == 0;
        if (free_format || MP3GetNextFrameInfo(s_h, &fi, s_in) != ERR_MP3_NONE)
        {
            drop(1); // only looked like the start of a frame
            continue;
        }
        unsigned char *p = s_in;
        int left = s_in_len;
        int err = MP3Decode(s_h, &p, &left, s_pcm, 0);
        if (err == ERR_MP3_INDATA_UNDERFLOW)
            return true; // frame still incomplete
        int used = s_in_len - left;
        if (err == ERR_MP3_NONE)
        {
            MP3GetLastFrameInfo(s_h, &fi);
            drop(used);
            if (fi.nChans < 1 || fi.outputSamps <= 0 || fi.samprate <= 0)
                continue;
            int n = fi.outputSamps / fi.nChans;
            // Put mono on both channels
            if (fi.nChans == 1)
            {
                for (int i = n - 1; i >= 0; i--)
                {
                    s_pcm[i * 2] = s_pcm[i * 2 + 1] = s_pcm[i];
                }
            }
            s_stats.sample_rate = fi.samprate;
            s_stats.channels = fi.nChans;
            s_stats.bitrate_kbps = fi.bitrate / 1000;
            s_stats.frames++;
            if (!emit(n, fi.samprate, out, ctx))
                return false;
        }
        else if (err == ERR_MP3_MAINDATA_UNDERFLOW)
        {
            drop(used > 0 ? used : 1); // normal right after joining a stream
        }
        else
        {
            s_stats.errors++;
            drop(used > 0 ? used : 1);
        }
    }
}

bool dec_feed(const uint8_t *data, size_t len, dec_out_fn out, void *ctx)
{
    if (!s_h)
        return false;
    while (len > 0)
    {
        size_t space = (size_t)(IN_SIZE - s_in_len);
        // should never happen: buffer full, nothing decodable
        if (space == 0)
        {
            s_in_len = 0;
            s_stats.errors++;
            space = IN_SIZE;
        }
        size_t k = len < space ? len : space;
        memcpy(s_in + s_in_len, data, k);
        s_in_len += (int)k;
        data += k;
        len -= k;
        if (!decode_available(out, ctx))
            return false;
    }
    return true;
}

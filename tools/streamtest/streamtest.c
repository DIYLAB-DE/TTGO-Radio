// Copyright (C) 2026 DIYLAB-DE
// This file is part of TTGO-Radio, licensed under the GNU General Public License version 3, see LICENSE. Additional permissions under section 7 apply, see ADDITIONAL-PERMISSION.md.

// PC test for the stream client and the decoder: fetches a real station, decodes a few seconds and writes a WAV file. Build and run: tools/streamtest/run.sh URL [seconds] [volume 0..20] [wav]
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "decoder.h"
#include "stream.h"

static FILE *s_wav;
static long s_frames, s_limit;
static double s_sumsq;
static int s_peak;
static long s_bytes_in;
static int s_titles;

static bool pcm_out(void *ctx, const int16_t *pcm, int frames)
{
    (void)ctx;
    fwrite(pcm, 4, (size_t)frames, s_wav);
    for (int i = 0; i < frames * 2; i++)
    {
        s_sumsq += (double)pcm[i] * pcm[i];
        int a = abs(pcm[i]);
        if (a > s_peak)
            s_peak = a;
    }
    s_frames += frames;
    return s_frames < s_limit;
}

static bool on_audio(void *ctx, const uint8_t *d, size_t len)
{
    (void)ctx;
    s_bytes_in += (long)len;
    return dec_feed(d, len, pcm_out, NULL);
}

static void on_title(void *ctx, const char *t)
{
    (void)ctx;
    s_titles++;
    printf("  Titel: \"%s\"\n", t);
}

static bool on_info(void *ctx, const stream_info_t *i)
{
    (void)ctx;
    printf("  Typ: %s | Name: %s | icy-br: %d | metaint: %d\n", i->content_type, i->icy_name,
           i->icy_br, i->metaint);
    return stream_is_mp3(i->content_type);
}

static bool should_stop(void *ctx)
{
    (void)ctx;
    // Safeguard: a lot read, nothing decoded -> not MP3
    return s_frames >= s_limit || (s_frames == 0 && s_bytes_in > 200000);
}

int main(int argc, char **argv)
{
    if (argc < 2)
    {
        fprintf(stderr, "Aufruf: streamtest URL [Sekunden] [Lautstärke] [wav]\n");
        return 2;
    }
    int secs = argc > 2 ? atoi(argv[2]) : 5;
    int vol = argc > 3 ? atoi(argv[3]) : 20;
    const char *wav = argc > 4 ? argv[4] : "out/out.wav";
    s_limit = (long)secs * DEC_OUT_RATE;
    s_wav = fopen(wav, "wb");
    if (!s_wav)
    {
        fprintf(stderr, "Ausgabedatei %s lässt sich nicht anlegen: %s\n", wav, strerror(errno));
        return 1;
    }
    unsigned char hdr[44] = { 0 };
    fwrite(hdr, 1, 44, s_wav);
    if (!dec_open())
        return 1;
    dec_set_volume(vol, 20);
    stream_cb_t cb = { on_audio, on_title, on_info, should_stop, NULL };
    int status = 0;
    stream_result_t r = stream_run(argv[1], &cb, &status);
    dec_stats_t st;
    dec_get_stats(&st);
    // WAV header
    unsigned data = (unsigned)(s_frames * 4), rate = DEC_OUT_RATE, br = rate * 4, riff = data + 36;
    unsigned fmt = 16;
    unsigned short pcm = 1, ch = 2, ba = 4, bits = 16;
    fseek(s_wav, 0, SEEK_SET);
    fwrite("RIFF", 1, 4, s_wav);
    fwrite(&riff, 4, 1, s_wav);
    fwrite("WAVEfmt ", 1, 8, s_wav);
    fwrite(&fmt, 4, 1, s_wav);
    fwrite(&pcm, 2, 1, s_wav);
    fwrite(&ch, 2, 1, s_wav);
    fwrite(&rate, 4, 1, s_wav);
    fwrite(&br, 4, 1, s_wav);
    fwrite(&ba, 2, 1, s_wav);
    fwrite(&bits, 2, 1, s_wav);
    fwrite("data", 1, 4, s_wav);
    fwrite(&data, 4, 1, s_wav);
    fclose(s_wav);
    double rms = s_frames ? sqrt(s_sumsq / (double)(s_frames * 2)) : 0;
    printf("  Ergebnis: %s (HTTP %d) | %ld Byte rein | %u Rahmen, %u Fehler | %d Hz %dch %d kbit/s\n",
           stream_result_text(r), status, s_bytes_in, st.frames, st.errors, st.sample_rate,
           st.channels, st.bitrate_kbps);
    printf("  PCM: %.2f s | Pegel %.1f dBFS | Spitze %d | Titel: %d\n",
           (double)s_frames / DEC_OUT_RATE, rms > 0 ? 20 * log10(rms / 32768.0) : -99.0, s_peak, s_titles);
    dec_close();
    return (st.frames > 0 && s_frames >= s_limit) ? 0 : 1;
}

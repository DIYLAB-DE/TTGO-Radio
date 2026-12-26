// Copyright (C) 2026 DIYLAB-DE
// This file is part of TTGO-Radio, licensed under the GNU General Public License version 3, see LICENSE. Additional permissions under section 7 apply, see ADDITIONAL-PERMISSION.md.

#include <stddef.h>
#include <string.h>
#include "gfx.h"

#define STRIP_H 4
static uint16_t s_buf[LCD_WIDTH * STRIP_H];

#define ELLIPSIS 0x2026

static inline uint16_t be16(uint16_t v)
{
    return (uint16_t)((v << 8) | (v >> 8));
}

// Reads one UTF-8 character. Invalid bytes are interpreted as Latin-1 (many stations send that).
static uint32_t utf8_next(const char **pp)
{
    const unsigned char *p = (const unsigned char *)*pp;
    uint32_t c = *p++;
    if (c >= 0xC0)
    {
        int n = (c >= 0xF0) ? 3 : (c >= 0xE0) ? 2
                                              : 1;
        uint32_t v = c & (0x3Fu >> n);
        int i = 0;
        while (i < n && (p[i] & 0xC0) == 0x80)
        {
            v = (v << 6) | (p[i] & 0x3Fu);
            i++;
        }
        if (i == n)
        {
            c = v;
            p += n;
        }
    }
    *pp = (const char *)p;
    return c;
}

static const glyph_t *find_glyph(const font_t *f, uint32_t cp)
{
    int lo = 0, hi = f->count - 1;
    while (lo <= hi)
    {
        int mid = (lo + hi) / 2;
        uint32_t m = f->glyphs[mid].cp;
        if (m == cp)
            return &f->glyphs[mid];
        if (m < cp)
            lo = mid + 1;
        else
            hi = mid - 1;
    }
    return NULL;
}

static const glyph_t *glyph_or_fallback(const font_t *f, uint32_t cp)
{
    const glyph_t *g = find_glyph(f, cp);
    if (!g && cp != '?')
        g = find_glyph(f, '?');
    return g;
}

// Width of [s, end)
static int width_range(const font_t *f, const char *s, const char *end)
{
    int w = 0;
    while (s < end && *s)
    {
        const glyph_t *g = glyph_or_fallback(f, utf8_next(&s));
        if (g)
            w += g->adv;
    }
    return w;
}

int gfx_text_width(const font_t *f, const char *s)
{
    return width_range(f, s, s + strlen(s));
}

void gfx_fill(int x, int y, int w, int h, uint16_t color)
{
    if (x < 0)
    {
        w += x;
        x = 0;
    }
    if (y < 0)
    {
        h += y;
        y = 0;
    }
    if (x + w > LCD_WIDTH)
        w = LCD_WIDTH - x;
    if (y + h > LCD_HEIGHT)
        h = LCD_HEIGHT - y;
    if (w <= 0 || h <= 0)
        return;
    uint16_t c = be16(color);
    int rows = h < STRIP_H ? h : STRIP_H;
    for (int i = 0; i < w * rows; i++)
        s_buf[i] = c;
    while (h > 0)
    {
        rows = h < STRIP_H ? h : STRIP_H;
        lcd_blit(x, y, w, rows, s_buf);
        y += rows;
        h -= rows;
    }
}

static void blend_lut(uint16_t fg, uint16_t bg, uint16_t lut[16])
{
    int fr = fg >> 11, fgn = (fg >> 5) & 0x3F, fb = fg & 0x1F;
    int br = bg >> 11, bgn = (bg >> 5) & 0x3F, bb = bg & 0x1F;
    for (int a = 0; a < 16; a++)
    {
        int r = br + ((fr - br) * a + 7) / 15;
        int g = bgn + ((fgn - bgn) * a + 7) / 15;
        int b = bb + ((fb - bb) * a + 7) / 15;
        lut[a] = be16((uint16_t)((r << 11) | (g << 5) | b));
    }
}

static void glyph_to_strip(const font_t *f, const glyph_t *g, int gx, int gy,
                           int strip_y, int rows, int w, const uint16_t *lut)
{
    const uint8_t *d = f->data + g->off;
    for (int r = 0; r < g->h; r++)
    {
        int by = gy + r - strip_y;
        if (by < 0 || by >= rows)
            continue;
        uint16_t *dst = s_buf + by * w;
        uint32_t idx = (uint32_t)r * g->w;
        for (int c = 0; c < g->w; c++, idx++)
        {
            int a = (idx & 1) ? (d[idx >> 1] & 0x0F) : (d[idx >> 1] >> 4);
            int px = gx + c;
            if (a && px >= 0 && px < w)
                dst[px] = lut[a];
        }
    }
}

// Fills the field and draws [s, end) from position tx, ty in the field, followed by the character ell if given.
static void text_at(int x, int y, int w, int h, const font_t *f, uint16_t fg, uint16_t bg,
                    int tx, int ty, const char *s, const char *end, const glyph_t *ell)
{
    if (x < 0 || y < 0 || w <= 0 || h <= 0 || x + w > LCD_WIDTH || y + h > LCD_HEIGHT)
        return;
    uint16_t lut[16];
    blend_lut(fg, bg, lut);
    uint16_t bgc = lut[0];

    for (int sy = 0; sy < h; sy += STRIP_H)
    {
        int rows = (h - sy) < STRIP_H ? (h - sy) : STRIP_H;
        for (int i = 0; i < w * rows; i++)
            s_buf[i] = bgc;
        if (sy + rows > ty && sy < ty + f->height + 4)
        {
            int pen = tx;
            const char *p = s;
            while (p < end && *p)
            {
                const glyph_t *g = glyph_or_fallback(f, utf8_next(&p));
                if (!g)
                    continue;
                if (g->w)
                    glyph_to_strip(f, g, pen + g->xo, ty + g->yo, sy, rows, w, lut);
                pen += g->adv;
            }
            if (ell)
                glyph_to_strip(f, ell, pen + ell->xo, ty + ell->yo, sy, rows, w, lut);
        }
        lcd_blit(x, y + sy, w, rows, s_buf);
    }
}

// Draws [s, end) into the field. With more set, "..." is appended.
static void text_range(int x, int y, int w, int h, const font_t *f, uint16_t fg, uint16_t bg,
                       int align, const char *s, const char *end, int more)
{
    const glyph_t *ell = more ? glyph_or_fallback(f, ELLIPSIS) : NULL;
    int tw = width_range(f, s, end) + (ell ? ell->adv : 0);
    int tx = (align == ALIGN_CENTER) ? (w - tw) / 2 : (align == ALIGN_RIGHT) ? (w - tw)
                                                                             : 0;
    text_at(x, y, w, h, f, fg, bg, tx, (h - f->height) / 2, s, end, ell);
}

// Longest beginning of [s, end) that fits into max_w (whole characters).
static const char *fit_prefix(const font_t *f, const char *s, const char *end, int max_w)
{
    int acc = 0;
    const char *p = s;
    while (p < end && *p)
    {
        const char *q = p;
        const glyph_t *g = glyph_or_fallback(f, utf8_next(&q));
        int adv = g ? g->adv : 0;
        if (acc + adv > max_w)
            break;
        acc += adv;
        p = q;
    }
    return p;
}

static const char *trim_end(const char *s, const char *end)
{
    while (end > s && end[-1] == ' ')
        end--;
    return end;
}

void gfx_text(int x, int y, int w, int h, const font_t *f, uint16_t fg, uint16_t bg,
              int align, const char *s)
{
    const char *end = s + strlen(s);
    if (width_range(f, s, end) <= w)
    {
        text_range(x, y, w, h, f, fg, bg, align, s, end, 0);
        return;
    }
    const glyph_t *ell = glyph_or_fallback(f, ELLIPSIS);
    const char *cut = fit_prefix(f, s, end, w - (ell ? ell->adv : 0));
    text_range(x, y, w, h, f, fg, bg, align, s, trim_end(s, cut), 1);
}

void gfx_icon(int x, int y, int w, int h, const font_t *f, uint16_t fg, uint16_t bg,
              const char *icon, bool flip)
{
    const char *end = icon;
    const glyph_t *g = *icon ? glyph_or_fallback(f, utf8_next(&end)) : NULL;
    int left = 0, top = 0, right = -1, bottom = -1; // edges of the visible area in the bitmap
    if (g)
    {
        const uint8_t *d = f->data + g->off;
        left = g->w;
        top = g->h;
        for (int i = 0; i < g->w * g->h; i++)
        {
            int c = i % g->w, r = i / g->w;
            if (((i & 1) ? (d[i >> 1] & 0x0F) : (d[i >> 1] >> 4)) == 0)
                continue;
            if (c < left)
                left = c;
            if (c > right)
                right = c;
            if (r < top)
                top = r;
            bottom = r;
        }
    }
    int tx = (w - (right - left + 1) + flip) / 2 - left - (g ? g->xo : 0);
    int ty = (h - (bottom - top + 1) + flip) / 2 - top - (g ? g->yo : 0);
    text_at(x, y, w, h, f, fg, bg, tx, ty, icon, end, NULL);
}

void gfx_text_wrap(int x, int y, int w, int line_h, int max_lines, const font_t *f,
                   uint16_t fg, uint16_t bg, const char *s)
{
    const char *end = s + strlen(s);
    for (int line = 0; line < max_lines; line++)
    {
        while (*s == ' ')
            s++;
        int last = (line == max_lines - 1);
        if (s >= end)
        {
            text_range(x, y + line * line_h, w, line_h, f, fg, bg, ALIGN_LEFT, s, s, 0);
            continue;
        }
        if (width_range(f, s, end) <= w)
        {
            text_range(x, y + line * line_h, w, line_h, f, fg, bg, ALIGN_LEFT, s, end, 0);
            s = end;
            continue;
        }
        if (last)
        {
            const glyph_t *ell = glyph_or_fallback(f, ELLIPSIS);
            const char *cut = fit_prefix(f, s, end, w - (ell ? ell->adv : 0));
            text_range(x, y + line * line_h, w, line_h, f, fg, bg, ALIGN_LEFT, s, trim_end(s, cut), 1);
            s = end;
            continue;
        }
        // Break at the last space that still fits - otherwise in the middle of the word
        const char *cut = fit_prefix(f, s, end, w);
        const char *brk = cut;
        if (cut < end && *cut != ' ')
        {
            while (brk > s && brk[-1] != ' ')
                brk--;
            if (brk == s)
                brk = cut;
        }
        text_range(x, y + line * line_h, w, line_h, f, fg, bg, ALIGN_LEFT, s, trim_end(s, brk), 0);
        s = brk;
    }
}

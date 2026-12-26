#!/usr/bin/env python3
"""Generates main/fonts.c and main/fonts.h: anti-aliased 4-bit fonts for the display.

Text comes from Inter (SIL OFL), icons from Font Awesome 4 (SIL OFL). The icons of the status bar are drawn by the script itself.
Usage:   python3 tools/mkfont.py
Needs Pillow. The generated files are part of the project, the normal build does not need the script.
"""
import math
import os
import sys
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
INTER = "/usr/share/fonts/opentype/inter/"
FA = "/usr/share/fonts/opentype/font-awesome/FontAwesome.otf"

# Character set: ASCII, Latin-1 and some typography (occurs in station names and titles)
TEXT = list(range(0x20, 0x7F)) + list(range(0xA1, 0x100)) + [
    0x2013, 0x2014, 0x2018, 0x2019, 0x201A, 0x201C, 0x201D, 0x201E, 0x2022, 0x2026, 0x20AC,
    0x0160, 0x0161, 0x017D, 0x017E, 0x0152, 0x0153, 0x0178,
]

# Icons: name -> code point in Font Awesome 4
ICONS = {
    "WIFI": 0xF1EB, "BT": 0xF294, "VOL": 0xF028, "VOL_LOW": 0xF027, "MUTE": 0xF026,
    "MUSIC": 0xF001, "PLAY": 0xF04B, "STOP": 0xF04D, "UP": 0xF077, "DOWN": 0xF078,
    "LEFT": 0xF053, "RIGHT": 0xF054, "OK": 0xF00C, "BACK": 0xF112, "COG": 0xF013,
    "WARN": 0xF071, "SEARCH": 0xF002, "INFO": 0xF05A, "HEADPHONES": 0xF025,
    "REFRESH": 0xF021, "LIST": 0xF03A, "PLUS": 0xF067, "MINUS": 0xF068, "GLOBE": 0xF0AC,
    "SIGNAL": 0xF012, "TIMES": 0xF00D, "BARS": 0xF0C9,
}

# Levels of the Wi-Fi icon, ICON_WIFI is full strength. Code points of their own from the private use area, which Font Awesome 4 does not occupy.
WIFI_ICONS = {"WIFI_1": 0xE001, "WIFI_2": 0xE002, "WIFI_3": 0xE003}

# name, text font, size, icon size, character set
FONTS = [
    ("font_s",  "Inter-Medium.otf",          13, 12, TEXT),
    ("font_m",  "Inter-Regular.otf",         16, 14, TEXT),
    ("font_l",  "InterDisplay-SemiBold.otf", 25, 20, TEXT),
    ("font_xl", "InterDisplay-Bold.otf",     46, 0,  [ord(c) for c in "0123456789%"]),
    ("font_h",  "InterDisplay-SemiBold.otf", 20, 0,  [ord(c) for c in "0123456789ABCDEF:-? "]),
]

BAR_ICON_H = 18     # height of the icons in the status bar, leaves one pixel free at the top and bottom of the 20 pixel high bar
WIFI_W = 24
BT_W = 12
VOL_W = 18
MUTE_W = 9
SUBPX = 16          # sampling points per pixel and direction when drawing
DIM = 0.25          # opacity of the arcs that are not lit when the signal is weak


def rasterize(w, h, inside):
    """Samples a shape and returns the opacity of each pixel from 0 to 15. inside(x, y) returns the opacity of a point from 0 to 1."""
    sub = [(i + 0.5) / SUBPX for i in range(SUBPX)]
    n = SUBPX * SUBPX
    return [int(sum(inside(x + i, y + j) for j in sub for i in sub) * 15 + n // 2) // n
            for y in range(h) for x in range(w)]


def draw_wifi(w, h, arcs):
    """Wi-Fi icon: a dot and three arcs with round ends, 45 degrees to both sides. arcs is the number of arcs that are lit, counted from the inside, the others are dimmed."""
    dot, stroke, step = 2.25, 2.5, 4.5              # radius of the dot, stroke width, distance between the arcs
    cx, cy = w / 2, h - dot
    radii = [(cy - stroke / 2 - i * step, 1 if i >= 3 - arcs else DIM) for i in range(3)]

    def inside(x, y):
        dx, dy = abs(x - cx), cy - y
        r = math.hypot(dx, dy)
        if r <= dot:
            return 1
        if dy >= dx:
            return max(v * (abs(r - a) <= stroke / 2) for a, v in radii)
        return max(v * (math.hypot(dx - a * math.sqrt(0.5), dy - a * math.sqrt(0.5)) <= stroke / 2) for a, v in radii)

    return rasterize(w, h, inside)


def draw_bt(w, h):
    """Bluetooth icon: vertical stroke exactly two pixels wide, with the line of the rune attached to it."""
    stroke, reach = 1.8, 5                          # stroke width of the slanted lines, their distance from the centre
    cx, cy, top = w / 2, h / 2, stroke / 2
    quarter = (cy - top) / 2
    upper = [(cx - reach, cy - quarter), (cx + reach, cy + quarter), (cx, h - top)]
    lower = [(cx - reach, cy + quarter), (cx + reach, cy - quarter), (cx, top)]
    lines = [(*a, *b) for path in (upper, lower) for a, b in zip(path, path[1:])]

    def dist(x, y, x0, y0, x1, y1):
        dx, dy = x1 - x0, y1 - y0
        t = max(0, min(1, ((x - x0) * dx + (y - y0) * dy) / (dx * dx + dy * dy)))
        return math.hypot(x - x0 - t * dx, y - y0 - t * dy)

    def inside(x, y):
        if abs(x - cx) <= 1 and top <= y <= h - top:
            return True
        return any(dist(x, y, *line) <= stroke / 2 for line in lines)

    return rasterize(w, h, inside)


def draw_speaker(w, h, radii):
    """Speaker: box, cone over the full height, to its right one sound wave with round ends per radius."""
    box_x, cone_x, edge_x, box_h = 4, 7.5, 9, 6     # end of the box, where the cone reaches full height, right edge of the cone, height of the box
    cx, cy, stroke, angle = 8, h / 2, 2, math.radians(50)

    def inside(x, y):
        dx, dy = x - cx, abs(y - cy)
        if x <= edge_x:
            open_ = min(1, max(0, (x - box_x) / (cone_x - box_x)))
            return dy <= box_h / 2 + open_ * (h - box_h) / 2
        if math.atan2(dy, dx) <= angle:
            return any(abs(math.hypot(dx, dy) - a) <= stroke / 2 for a in radii)
        return any(math.hypot(dx - a * math.cos(angle), dy - a * math.sin(angle)) <= stroke / 2 for a in radii)

    return rasterize(w, h, inside)


def render(font, ch, ascent, pad=8):
    """Renders a character onto the baseline and returns (w, h, xoff, yoff, advance, alpha[])."""
    size = font.size * 3 + pad * 2
    img = Image.new("L", (size, size), 0)
    d = ImageDraw.Draw(img)
    bx, by = pad + font.size, pad + font.size * 2          # position of the baseline
    d.text((bx, by), ch, font=font, fill=255, anchor="ls")
    adv = int(round(font.getlength(ch)))
    box = img.getbbox()
    if not box:
        return 0, 0, 0, 0, adv, []
    x0, y0, x1, y1 = box
    crop = img.crop(box)
    px = [min(15, (v + 8) // 17) for v in crop.tobytes()]
    # keep margins that are empty after quantisation - they make no difference
    return x1 - x0, y1 - y0, x0 - bx, y0 - (by - ascent), adv, px


def has_glyph(font, cp, notdef):
    m = font.getmask(chr(cp))
    return not (m.size == notdef.size and bytes(m) == bytes(notdef)) or cp == 0x20


def emit_font(c, name, height, ascent, glyphs):
    """Appends a font to the lines c of fonts.c and returns the size of its bitmaps. glyphs: (cp, w, h, xo, yo, adv, px)"""
    data = bytearray()
    recs = []
    for cp, w, h, xo, yo, adv, px in sorted(glyphs):
        off = len(data)
        for i in range(0, len(px), 2):
            hi = px[i]
            lo = px[i + 1] if i + 1 < len(px) else 0
            data.append((hi << 4) | lo)
        recs.append("    {0x%04X, %d, %d, %d, %d, %d, %d}," % (cp, w, h, xo, yo, adv, off))
    c.append("static const uint8_t %s_data[] = {" % name)
    for i in range(0, len(data), 24):
        c.append("    " + ",".join("%d" % b for b in data[i:i + 24]) + ",")
    c.append("};")
    c.append("static const glyph_t %s_glyphs[] = {" % name)
    c.extend(recs)
    c.append("};")
    c.append("const font_t %s = {%d, %d, %d, %s_glyphs, %s_data};" %
             (name, height, ascent, len(recs), name, name))
    c.append("")
    return len(data)


def main():
    c = ['// Generated by tools/mkfont.py, do not edit by hand.',
         '#include "fonts.h"', '']
    h = ['#ifndef FONTS_H', '#define FONTS_H', '',
         '// Generated by tools/mkfont.py, do not edit by hand.', '',
         '#include <stdint.h>', '',
         '/**',
         ' * @brief A character of a font',
         ' *',
         ' * The bitmap has 4 bits of opacity per pixel and is packed row by row, upper nibble first.',
         ' */',
         'typedef struct {', '    uint16_t cp;      ///< Unicode code point',
         '    uint8_t  w, h;    ///< size of the bitmap',
         '    int8_t   xo, yo;  ///< offset: xo from the pen position, yo from the top of the line',
         '    uint8_t  adv;     ///< advance width', '    uint32_t off;     ///< start in data[]',
         '} glyph_t;', '',
         '/**',
         ' * @brief A font in a fixed size',
         ' */',
         'typedef struct {', '    uint8_t  height;  ///< line height',
         '    uint8_t  ascent;  ///< baseline from the top of the line',
         '    uint16_t count;   ///< number of characters',
         '    const glyph_t *glyphs;   ///< sorted by cp in ascending order',
         '    const uint8_t *data;     ///< packed bitmaps of all characters',
         '} font_t;', '',
         '// Icons as UTF-8 sequences']
    for name, cp in sorted({**ICONS, **WIFI_ICONS}.items()):
        utf8 = "".join("\\x%02X" % b for b in chr(cp).encode("utf-8"))
        h.append('#define ICON_%-11s "%s"' % (name, utf8))
    h.append('')
    total = 0
    for name, file, size, isize, cps in FONTS:
        font = ImageFont.truetype(INTER + file, size)
        ascent, descent = font.getmetrics()
        # Inter has generous metrics, tighten them a little for the small display
        cap = -font.getbbox("H", anchor="ls")[1]
        desc = font.getbbox("gjpqy", anchor="ls")[3]
        top = cap + max(2, round(size * 0.22))       # space for umlaut dots and accents
        height = top + desc + 1
        notdef = font.getmask(chr(0xFFFF))
        glyphs = []
        missing = []
        for cp in sorted(set(cps)):
            if not has_glyph(font, cp, notdef):
                missing.append(cp)
                continue
            glyphs.append((cp,) + render(font, chr(cp), top))
        if isize:
            ifont = ImageFont.truetype(FA, isize)
            inotdef = ifont.getmask(chr(0xFFFF))
            for iname, cp in ICONS.items():
                if not has_glyph(ifont, cp, inotdef):
                    sys.exit("Symbol %s (U+%04X) fehlt in Font Awesome" % (iname, cp))
                # Centre icons vertically on the cap height
                w, hh, xo, yo, adv, px = render(ifont, chr(cp), 0)
                yo = top - cap + (cap - hh) // 2
                glyphs.append((cp, w, hh, xo, yo, adv, px))
        size_data = emit_font(c, name, height, top, glyphs)
        h.append("extern const font_t %s;   ///< %s %d px, line height %d" %
                 (name, file.replace(".otf", ""), size, height))
        if name == "font_h":
            adv = {g[0]: g[5] for g in glyphs}
            worst = 12 * max(adv[ord(c)] for c in "0123456789ABCDEF") + 5 * adv[ord(":")]
            print("         breiteste denkbare MAC-Adresse: %d px (Platz: 208 px)" % worst)
            assert worst <= 208
        total += size_data + len(glyphs) * 12
        print("%-8s %-26s %2d px: %3d Zeichen, Zeilenhöhe %2d, %6d Byte%s" %
              (name, file, size, len(glyphs), height, size_data,
               ("  (fehlend: %s)" % " ".join("U+%04X" % m for m in missing)) if missing else ""))
    bar = [({**ICONS, **WIFI_ICONS}[icon], w, BAR_ICON_H, 0, 0, w, px) for icon, w, px in (
        ("WIFI_1", WIFI_W, draw_wifi(WIFI_W, BAR_ICON_H, 0)),
        ("WIFI_2", WIFI_W, draw_wifi(WIFI_W, BAR_ICON_H, 1)),
        ("WIFI_3", WIFI_W, draw_wifi(WIFI_W, BAR_ICON_H, 2)),
        ("WIFI", WIFI_W, draw_wifi(WIFI_W, BAR_ICON_H, 3)),
        ("BT", BT_W, draw_bt(BT_W, BAR_ICON_H)),
        ("VOL", VOL_W, draw_speaker(VOL_W, BAR_ICON_H, (5, 9))),
        ("MUTE", MUTE_W, draw_speaker(MUTE_W, BAR_ICON_H, ())))]
    total += emit_font(c, "font_bar", BAR_ICON_H, BAR_ICON_H, bar) + len(bar) * 12
    h.append("extern const font_t font_bar;   ///< only ICON_WIFI, ICON_WIFI_1 to ICON_WIFI_3, ICON_BT, ICON_VOL and ICON_MUTE for the status bar, height %d" % BAR_ICON_H)
    with open(os.path.join(ROOT, "main", "fonts.c"), "w") as f:
        f.write("\n".join(c) + "\n")
    h.extend(["", "#endif // FONTS_H"])
    with open(os.path.join(ROOT, "main", "fonts.h"), "w") as f:
        f.write("\n".join(h) + "\n")
    print("zusammen ca. %d KB Flash" % (total // 1024))


if __name__ == "__main__":
    main()

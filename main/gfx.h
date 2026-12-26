// Copyright (C) 2026 DIYLAB-DE
// This file is part of TTGO-Radio, licensed under the GNU General Public License version 3, see LICENSE. Additional permissions under section 7 apply, see ADDITIONAL-PERMISSION.md.

#ifndef GFX_H
#define GFX_H

#include <stdbool.h>
#include <stdint.h>
#include "fonts.h"

// Small drawing layer: filled areas and anti-aliased text. Draws in strips through a fixed buffer of 1.9 KB, a frame buffer is not needed. Platform-neutral, also runs in the PC simulator tools/uisim.

#define LCD_WIDTH  240 ///< width of the picture in landscape format
#define LCD_HEIGHT 135 ///< height of the picture in landscape format

#define RGB(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3))) ///< colour in RGB565

/**
 * @brief Alignment of a text in its field
 */
enum
{
    ALIGN_LEFT,
    ALIGN_CENTER,
    ALIGN_RIGHT
};

/**
 * @brief Transfers a rectangle to the display
 * @param x Left edge
 * @param y Top edge
 * @param w Width
 * @param h Height
 * @param px Pixels in RGB565, high byte first
 *
 * Provided by the display driver. Must complete synchronously, the buffer is reused right afterwards.
 */
void lcd_blit(int x, int y, int w, int h, const uint16_t *px);

/**
 * @brief Fills a rectangle with one colour
 */
void gfx_fill(int x, int y, int w, int h, uint16_t color);

/**
 * @brief Returns the width of a text in pixels
 * @param f Font
 * @param s Text in UTF-8
 */
int gfx_text_width(const font_t *f, const char *s);

/**
 * @brief Draws a line of text into a field
 * @param x Left edge of the field
 * @param y Top edge of the field
 * @param w Width of the field
 * @param h Height of the field
 * @param f Font
 * @param fg Text colour
 * @param bg Background colour
 * @param align ALIGN_LEFT, ALIGN_CENTER or ALIGN_RIGHT
 * @param s Text in UTF-8
 *
 * The rest of the field is filled with `bg`. Text that is too long ends with "...".
 */
void gfx_text(int x, int y, int w, int h, const font_t *f, uint16_t fg, uint16_t bg,
              int align, const char *s);

/**
 * @brief Draws an icon exactly in the centre of a field
 * @param x Left edge of the field
 * @param y Top edge of the field
 * @param w Width of the field
 * @param h Height of the field
 * @param f Font
 * @param fg Colour of the icon
 * @param bg Background colour
 * @param icon Icon (ICON_...), an empty text only fills the field
 * @param flip true if the picture is rotated by 180 degrees
 *
 * What is centred is the visible area of the icon, not its place in a line of text. If one pixel is left over, it is on the right and at the bottom, with a rotated picture on the left and at the top. On the glass the icon is therefore in the same place in both positions.
 */
void gfx_icon(int x, int y, int w, int h, const font_t *f, uint16_t fg, uint16_t bg,
              const char *icon, bool flip);

/**
 * @brief Draws text with word wrapping
 * @param x Left edge of the field
 * @param y Top edge of the field
 * @param w Width of the field
 * @param line_h Height of a line
 * @param max_lines Highest number of lines
 * @param f Font
 * @param fg Text colour
 * @param bg Background colour
 * @param s Text in UTF-8
 *
 * Always fills all `max_lines` lines, including empty ones. If the text does not fit, the last line ends with "...".
 */
void gfx_text_wrap(int x, int y, int w, int line_h, int max_lines, const font_t *f,
                   uint16_t fg, uint16_t bg, const char *s);

#endif // GFX_H

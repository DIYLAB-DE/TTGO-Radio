// Copyright (C) 2026 DIYLAB-DE
// This file is part of TTGO-Radio, licensed under the GNU General Public License version 3, see LICENSE. Additional permissions under section 7 apply, see ADDITIONAL-PERMISSION.md.

#ifndef LCD_H
#define LCD_H

#include <stdbool.h>
#include <stdint.h>

/**
 * @brief Brings the display into operation
 * @param flip true rotates the picture by 180 degrees
 * @param brightness Brightness from 0 to 100
 */
void lcd_init(bool flip, int brightness);

/**
 * @brief Rotates the picture by 180 degrees
 * @param flip true for the rotated position
 *
 * The picture must be redrawn afterwards.
 */
void lcd_set_flip(bool flip);

/**
 * @brief Sets the backlight
 * @param percent Brightness from 0 to 100
 */
void lcd_backlight(int percent);

/**
 * @brief Reads one row of pixels back from the display memory
 * @param y Row from 0, counted from the top
 * @param px Destination for `LCD_WIDTH` pixels in RGB565, low byte first
 * @return false if the transfer fails
 *
 * Returns the actual content of the display memory, upright even if the picture is rotated. Takes about 2.5 ms and blocks for that time. Call it only from the task that also draws, both share the bus.
 */
bool lcd_read_row(int y, uint16_t *px);

#endif // LCD_H

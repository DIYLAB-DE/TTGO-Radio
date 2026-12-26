// Copyright (C) 2026 DIYLAB-DE
// This file is part of TTGO-Radio, licensed under the GNU General Public License version 3, see LICENSE. Additional permissions under section 7 apply, see ADDITIONAL-PERMISSION.md.

#ifndef BOARD_H
#define BOARD_H

// LilyGO TTGO T-Display: ESP32, ST7789 with 135x240 pixels, two buttons

#define APP_NAME    "TTGO-Radio" ///< name shown over Bluetooth, on the info page and by the access point during setup
#define APP_VERSION "v26.12.26"  ///< firmware version: v<YY>.<M>.<D>[.<R>], the release date without leading zeros, R counts further releases on the same day from 1

// Display
#define PIN_LCD_MOSI 19 ///< SPI data
#define PIN_LCD_SCLK 18 ///< SPI clock
#define PIN_LCD_CS   5  ///< chip select
#define PIN_LCD_DC   16 ///< selects data or command
#define PIN_LCD_RST  23 ///< reset
#define PIN_LCD_BL   4  ///< backlight

// Buttons
#define PIN_BTN_GPIO35 35 ///< input only, pull-up on the board
#define PIN_BTN_GPIO0  0  ///< BOOT button

#define VOLUME_MAX 20 ///< highest volume step

#endif // BOARD_H

// Copyright (C) 2026 DIYLAB-DE
// This file is part of TTGO-Radio, licensed under the GNU General Public License version 3, see LICENSE. Additional permissions under section 7 apply, see ADDITIONAL-PERMISSION.md.

#ifndef UI_DRAW_H
#define UI_DRAW_H

#include <stdbool.h>
#include <stdint.h>

// Screen layouts. Platform-neutral: receives a complete model and draws only what has changed since the last call.

/**
 * @brief Kind of screen
 */
typedef enum
{
    SCR_MAIN,   ///< main view with station and title
    SCR_VOLUME, ///< large volume display
    SCR_MENU,   ///< menu or list
    SCR_MESSAGE ///< message page
} ui_screen_t;

/**
 * @brief Wi-Fi icon in the status bar
 */
enum
{
    UI_WIFI_OFF,
    UI_WIFI_CONNECTING,
    UI_WIFI_OK,
    UI_WIFI_AP
};

/**
 * @brief Bluetooth icon in the status bar
 */
enum
{
    UI_BT_NONE,
    UI_BT_SEARCHING,
    UI_BT_CONNECTING,
    UI_BT_OK
};

/**
 * @brief Playback state in the main view
 */
enum
{
    UI_PLAY_STOPPED,
    UI_PLAY_CONNECTING,
    UI_PLAY_BUFFERING,
    UI_PLAY_PLAYING,
    UI_PLAY_ERROR
};

/**
 * @brief Icons next to the two buttons
 */
enum
{
    HINT_NONE,
    HINT_UP,
    HINT_DOWN,
    HINT_OK,
    HINT_BACK,
    HINT_PLUS,
    HINT_MINUS,
    HINT_NEXT
};

#define UI_MENU_MAX  12 ///< highest number of menu entries
#define UI_MSG_LINES 5  ///< lines of a message page
#define UI_VU_STEPS  24 ///< segments of the level meter per channel

/**
 * @brief Appearance of a line on the message page
 */
enum
{
    MSG_SMALL,
    MSG_NORMAL,
    MSG_ACCENT,
    MSG_BIG ///< hexadecimal digits only, for the MAC address
};

/**
 * @brief Everything a screen shows
 */
typedef struct
{
    ui_screen_t screen;  ///< kind of screen
    bool flip;           ///< true: the buttons are to the left of the picture
    uint8_t hint_top;    ///< icon next to the upper button (HINT_...)
    uint8_t hint_bottom; ///< icon next to the lower button (HINT_...)
    bool hint_menu;      ///< icon in the middle: both buttons together open the menu

    // Status bar
    uint8_t wifi;       ///< UI_WIFI_...
    uint8_t wifi_level; ///< signal strength from 1 (weak) to 4 (strong), only valid with UI_WIFI_OK
    uint8_t bt;         ///< UI_BT_...
    char bt_name[33];   ///< name of the Bluetooth device
    uint8_t volume;     ///< 0 to volume_max
    uint8_t volume_max; ///< highest volume step

    // Main view
    int st_index;     ///< number of the station from 0 within the selection, -1: not part of it
    int st_count;     ///< number of stations in the selection: all used slots or only the favourites
    char st_name[64]; ///< short name of the station
    char title[128];  ///< current title
    uint8_t play;     ///< UI_PLAY_...
    char foot[48];    ///< footer, for example "128 kbit/s MP3" or an error text
    uint8_t vu[2];    ///< level left and right from 0 to UI_VU_STEPS, only visible with UI_PLAY_PLAYING

    // Menu and lists
    char menu_title[32];              ///< heading
    char menu_items[UI_MENU_MAX][40]; ///< entries
    int menu_count;                   ///< number of entries
    int menu_sel;                     ///< selected entry from 0

    // Message page
    char msg_title[32];              ///< heading
    char msg[UI_MSG_LINES][44];      ///< lines
    uint8_t msg_style[UI_MSG_LINES]; ///< appearance of each line (MSG_...)
} ui_model_t;

/**
 * @brief Draws the model
 * @param m Model
 * @param force true redraws everything, for example after power-on or after rotating the picture
 */
void ui_draw(const ui_model_t *m, bool force);

/**
 * @brief Draws only the level meter of the main view
 * @param m Model whose other values have not changed since the last `ui_draw()`
 *
 * Transfers only segments that turn on or off. Does nothing if another view is on the display.
 */
void ui_draw_vu(const ui_model_t *m);

#endif // UI_DRAW_H

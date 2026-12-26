// Copyright (C) 2026 DIYLAB-DE
// This file is part of TTGO-Radio, licensed under the GNU General Public License version 3, see LICENSE. Additional permissions under section 7 apply, see ADDITIONAL-PERMISSION.md.

#ifndef STRINGS_MENU_H
#define STRINGS_MENU_H

#include <stddef.h>
#include <stdint.h>

#include "I18n.h"

/**
 * @brief Keys for user-visible texts of the menu
 *
 * Menu entries, Bluetooth search and device list. When adding a key, also extend the pointer table in `Strings_menu.c`. The `_Static_assert` there prevents the enum and the table from drifting apart.
 */
typedef enum
{
    MENU_TITLE = I18N_KEY_BASE(I18N_MODULE_MENU), ///< "Menu"
    MENU_STOP,                                    ///< "Stop playback"
    MENU_START,                                   ///< "Start playback"
    MENU_STATIONS_ALL,                            ///< "Stations: all"
    MENU_STATIONS_FAV,                            ///< "Stations: favourites"
    MENU_BT_SEARCH,                               ///< "Find Bluetooth device"
    MENU_WIFI,                                    ///< "Set up Wi-Fi"
    MENU_FLIP,                                    ///< "Rotate display"
    MENU_LANGUAGE,                                ///< "Language: English"
    MENU_BT_SCANNING,                             ///< "Searching..."
    MENU_BT_HINT1,                                ///< "Put your speaker or headphones"
    MENU_BT_HINT2,                                ///< "into pairing mode now."
    MENU_BT_CHOOSE,                               ///< "Choose device"
    MENU_BT_NOTHING,                              ///< "Nothing found"
    MENU_BT_AGAIN,                                ///< "Search again"

    MENU_KEY_END ///< end marker for sanity checks
} MenuKey;

/**
 * @brief Number of keys in this module
 */
#define MENU_KEY_COUNT ((size_t)(MENU_KEY_END - I18N_KEY_BASE(I18N_MODULE_MENU)))

#endif // STRINGS_MENU_H

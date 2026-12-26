// Copyright (C) 2026 DIYLAB-DE
// This file is part of TTGO-Radio, licensed under the GNU General Public License version 3, see LICENSE. Additional permissions under section 7 apply, see ADDITIONAL-PERMISSION.md.

#ifndef STRINGS_SETUP_H
#define STRINGS_SETUP_H

#include <stddef.h>
#include <stdint.h>

#include "I18n.h"

/**
 * @brief Keys for user-visible texts of the Wi-Fi setup and the info page
 *
 * Setup page with access point, address and MAC address, and the lines of the info page. When adding a key, also extend the pointer table in `Strings_setup.c`. The `_Static_assert` there prevents the enum and the table from drifting apart.
 */
typedef enum
{
    SETUP_TITLE = I18N_KEY_BASE(I18N_MODULE_SETUP), ///< "Wi-Fi setup"
    SETUP_JOIN,                                     ///< "Join Wi-Fi "%s","
    SETUP_OPEN,                                     ///< "then open in your browser:"
    SETUP_FAILED,                                   ///< "That did not work. Again:"
    SETUP_AGAIN,                                    ///< "Wi-Fi "%s", then:"
    SETUP_MAC,                                      ///< "MAC address of this radio:"
    SETUP_TRYING,                                   ///< "Connecting to"
    SETUP_TRYING_NAME,                              ///< "%s..."
    SETUP_OK,                                       ///< "Connected!"
    SETUP_WEB,                                      ///< "Web interface now at:"
    SETUP_INFO_WIFI,                                ///< "Wi-Fi: %s (%d dBm)"
    SETUP_INFO_NO_WIFI,                             ///< "Wi-Fi: not connected"
    SETUP_INFO_UPTIME,                              ///< "Running for %d min"

    SETUP_KEY_END ///< end marker for sanity checks
} SetupKey;

/**
 * @brief Number of keys in this module
 */
#define SETUP_KEY_COUNT ((size_t)(SETUP_KEY_END - I18N_KEY_BASE(I18N_MODULE_SETUP)))

#endif // STRINGS_SETUP_H

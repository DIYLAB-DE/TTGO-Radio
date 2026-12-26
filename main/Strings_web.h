// Copyright (C) 2026 DIYLAB-DE
// This file is part of TTGO-Radio, licensed under the GNU General Public License version 3, see LICENSE. Additional permissions under section 7 apply, see ADDITIONAL-PERMISSION.md.

#ifndef STRINGS_WEB_H
#define STRINGS_WEB_H

#include <stddef.h>
#include <stdint.h>

#include "I18n.h"

/**
 * @brief Keys for responses to the web interface
 *
 * Error messages the web server returns when saving the station list or the Wi-Fi credentials and for the screenshot. When adding a key, also extend the pointer table in `Strings_web.c`. The `_Static_assert` there prevents the enum and the table from drifting apart.
 */
typedef enum
{
    WEB_SLOT_SHORT = I18N_KEY_BASE(I18N_MODULE_WEB), ///< "Slot %d: short name missing or too long"
    WEB_SLOT_NAME,                                   ///< "Slot %d: name missing or too long"
    WEB_SLOT_URL,                                    ///< "Slot %d: address missing or too long"
    WEB_SLOT_SCHEME,                                 ///< "Slot %d: address must start with http:// or https://"
    WEB_SLOT_SPACE,                                  ///< "Slot %d: address contains spaces"
    WEB_SLOT_CHARS,                                  ///< "Slot %d: invalid characters in the text"
    WEB_SLOT_FAV,                                    ///< "Slot %d: an empty slot cannot be a favourite"
    WEB_SLOT_FORMAT,                                 ///< "Slot %d: details incomplete or invalid"
    WEB_LIST_SLOTS,                                  ///< "The list must have exactly %d slots"
    WEB_STALE,                                       ///< "The station list has been changed in the meantime. Please reload."
    WEB_BAD_REQUEST,                                 ///< "Details incomplete or invalid"
    WEB_TOO_BIG,                                     ///< "List too large"
    WEB_SAVE_FAILED,                                 ///< "Saving failed"
    WEB_BAD_CMD,                                     ///< "Unknown command"
    WEB_TOO_LONG,                                    ///< "Input too long"
    WEB_BAD_WIFI,                                    ///< "Invalid network name or password (password: 8 to 63 characters)"
    WEB_SHOT_FAILED,                                 ///< "The screenshot did not work. Please try again."
    WEB_FOREIGN,                                     ///< "This request came from another website and was rejected."

    WEB_KEY_END ///< end marker for sanity checks
} WebKey;

/**
 * @brief Number of keys in this module
 */
#define WEB_KEY_COUNT ((size_t)(WEB_KEY_END - I18N_KEY_BASE(I18N_MODULE_WEB)))

#endif // STRINGS_WEB_H

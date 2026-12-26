// Copyright (C) 2026 DIYLAB-DE
// This file is part of TTGO-Radio, licensed under the GNU General Public License version 3, see LICENSE. Additional permissions under section 7 apply, see ADDITIONAL-PERMISSION.md.

#ifndef STRINGS_COMMON_H
#define STRINGS_COMMON_H

#include <stddef.h>
#include <stdint.h>

#include "I18n.h"

/**
 * @brief Keys for texts that several modules use
 *
 * These texts appear in several places (back, error, device names). When adding a key, also extend the pointer table in `Strings_common.c`. The `_Static_assert` there prevents the enum and the table from drifting apart.
 */
typedef enum
{
    COMMON_BACK = I18N_KEY_BASE(I18N_MODULE_COMMON), ///< "Back"
    COMMON_ERROR,                                    ///< "Error"
    COMMON_INFO,                                     ///< "Info"
    COMMON_BLUETOOTH,                                ///< "Bluetooth"
    COMMON_DEVICE,                                   ///< "Device"
    COMMON_NO_MEMORY,                                ///< "Not enough memory"

    COMMON_KEY_END ///< end marker for sanity checks
} CommonKey;

/**
 * @brief Number of keys in this module
 */
#define COMMON_KEY_COUNT ((size_t)(COMMON_KEY_END - I18N_KEY_BASE(I18N_MODULE_COMMON)))

#endif // STRINGS_COMMON_H

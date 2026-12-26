// Copyright (C) 2026 DIYLAB-DE
// This file is part of TTGO-Radio, licensed under the GNU General Public License version 3, see LICENSE. Additional permissions under section 7 apply, see ADDITIONAL-PERMISSION.md.

#include "Strings_common.h"
#include "I18n.h"

// ===================================================================
// Literals (German)
// ===================================================================

static const char DE_BACK[] = "Zurück";
static const char DE_ERROR[] = "Fehler";
static const char DE_INFO[] = "Info";
static const char DE_BLUETOOTH[] = "Bluetooth";
static const char DE_DEVICE[] = "Gerät";
static const char DE_NO_MEMORY[] = "Zu wenig Speicher";

// ===================================================================
// Literals (British English)
// ===================================================================

static const char EN_BACK[] = "Back";
static const char EN_ERROR[] = "Error";
static const char EN_INFO[] = "Info";
static const char EN_BLUETOOTH[] = "Bluetooth";
static const char EN_DEVICE[] = "Device";
static const char EN_NO_MEMORY[] = "Not enough memory";

// ===================================================================
// Pointer table [key][language]
// ===================================================================

static const char *const COMMON_TABLE[][LANG_COUNT] = {
    { DE_BACK, EN_BACK },
    { DE_ERROR, EN_ERROR },
    { DE_INFO, EN_INFO },
    { DE_BLUETOOTH, EN_BLUETOOTH },
    { DE_DEVICE, EN_DEVICE },
    { DE_NO_MEMORY, EN_NO_MEMORY }
};

_Static_assert(sizeof(COMMON_TABLE) / sizeof(COMMON_TABLE[0]) == COMMON_KEY_COUNT,
               "COMMON_TABLE / CommonKey out of sync");

// Fallback for the unlikely case of a missing entry
static const char EMPTY_STR[] = "";

// ===================================================================
// Lookup function (called by I18n.c)
// ===================================================================

/**
 * @brief Returns the localised text for a key and a language
 */
const char *i18n_getCommon(CommonKey key, LangIndex lang)
{
    const size_t idx = I18N_KEY_INDEX(key);
    if (I18N_KEY_MODULE(key) != I18N_MODULE_COMMON || idx >= COMMON_KEY_COUNT)
        return EMPTY_STR;

    size_t li = (size_t)lang;
    if (li >= LANG_COUNT)
        li = 0;

    const char *p = COMMON_TABLE[idx][li];
    if (!p && li != 0)
        p = COMMON_TABLE[idx][0];
    return p ? p : EMPTY_STR;
}

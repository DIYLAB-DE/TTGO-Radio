// Copyright (C) 2026 DIYLAB-DE
// This file is part of TTGO-Radio, licensed under the GNU General Public License version 3, see LICENSE. Additional permissions under section 7 apply, see ADDITIONAL-PERMISSION.md.

#include "Strings_setup.h"
#include "I18n.h"

// ===================================================================
// Literals (German)
// ===================================================================

static const char DE_TITLE[] = "WLAN einrichten";
static const char DE_JOIN[] = "WLAN \"%s\" wählen,";
static const char DE_OPEN[] = "dann im Browser öffnen:";
static const char DE_FAILED[] = "Hat nicht geklappt. Nochmal:";
static const char DE_AGAIN[] = "WLAN \"%s\", dann:";
static const char DE_MAC[] = "MAC-Adresse dieses Radios:";
static const char DE_TRYING[] = "Verbinde mit";
static const char DE_TRYING_NAME[] = "%s...";
static const char DE_OK[] = "Verbunden!";
static const char DE_WEB[] = "Weboberfläche jetzt unter:";
static const char DE_INFO_WIFI[] = "WLAN: %s (%d dBm)";
static const char DE_INFO_NO_WIFI[] = "WLAN: nicht verbunden";
static const char DE_INFO_UPTIME[] = "Läuft seit %d min";

// ===================================================================
// Literals (British English)
// ===================================================================

static const char EN_TITLE[] = "Wi-Fi setup";
static const char EN_JOIN[] = "Join Wi-Fi \"%s\",";
static const char EN_OPEN[] = "then open in your browser:";
static const char EN_FAILED[] = "That did not work. Again:";
static const char EN_AGAIN[] = "Wi-Fi \"%s\", then:";
static const char EN_MAC[] = "MAC address of this radio:";
static const char EN_TRYING[] = "Connecting to";
static const char EN_TRYING_NAME[] = "%s...";
static const char EN_OK[] = "Connected!";
static const char EN_WEB[] = "Web interface now at:";
static const char EN_INFO_WIFI[] = "Wi-Fi: %s (%d dBm)";
static const char EN_INFO_NO_WIFI[] = "Wi-Fi: not connected";
static const char EN_INFO_UPTIME[] = "Running for %d min";

// ===================================================================
// Pointer table [key][language]
// ===================================================================

static const char *const SETUP_TABLE[][LANG_COUNT] = {
    { DE_TITLE, EN_TITLE },
    { DE_JOIN, EN_JOIN },
    { DE_OPEN, EN_OPEN },
    { DE_FAILED, EN_FAILED },
    { DE_AGAIN, EN_AGAIN },
    { DE_MAC, EN_MAC },
    { DE_TRYING, EN_TRYING },
    { DE_TRYING_NAME, EN_TRYING_NAME },
    { DE_OK, EN_OK },
    { DE_WEB, EN_WEB },
    { DE_INFO_WIFI, EN_INFO_WIFI },
    { DE_INFO_NO_WIFI, EN_INFO_NO_WIFI },
    { DE_INFO_UPTIME, EN_INFO_UPTIME }
};

_Static_assert(sizeof(SETUP_TABLE) / sizeof(SETUP_TABLE[0]) == SETUP_KEY_COUNT,
               "SETUP_TABLE / SetupKey out of sync");

// Fallback for the unlikely case of a missing entry
static const char EMPTY_STR[] = "";

// ===================================================================
// Lookup function (called by I18n.c)
// ===================================================================

/**
 * @brief Returns the localised text for a key and a language
 */
const char *i18n_getSetup(SetupKey key, LangIndex lang)
{
    const size_t idx = I18N_KEY_INDEX(key);
    if (I18N_KEY_MODULE(key) != I18N_MODULE_SETUP || idx >= SETUP_KEY_COUNT)
        return EMPTY_STR;

    size_t li = (size_t)lang;
    if (li >= LANG_COUNT)
        li = 0;

    const char *p = SETUP_TABLE[idx][li];
    if (!p && li != 0)
        p = SETUP_TABLE[idx][0];
    return p ? p : EMPTY_STR;
}

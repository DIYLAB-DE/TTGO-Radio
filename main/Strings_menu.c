// Copyright (C) 2026 DIYLAB-DE
// This file is part of TTGO-Radio, licensed under the GNU General Public License version 3, see LICENSE. Additional permissions under section 7 apply, see ADDITIONAL-PERMISSION.md.

#include "Strings_menu.h"
#include "I18n.h"

// ===================================================================
// Literals (German)
// ===================================================================

static const char DE_TITLE[] = "Menü";
static const char DE_STOP[] = "Wiedergabe anhalten";
static const char DE_START[] = "Wiedergabe starten";
static const char DE_STATIONS_ALL[] = "Sender: alle";
static const char DE_STATIONS_FAV[] = "Sender: Favoriten";
static const char DE_BT_SEARCH[] = "Bluetooth-Gerät suchen";
static const char DE_WIFI[] = "WLAN einrichten";
static const char DE_FLIP[] = "Anzeige drehen";
static const char DE_LANGUAGE[] = "Sprache: Deutsch";
static const char DE_BT_SCANNING[] = "Suche läuft...";
static const char DE_BT_HINT1[] = "Lautsprecher oder Kopfhörer";
static const char DE_BT_HINT2[] = "in den Kopplungsmodus bringen.";
static const char DE_BT_CHOOSE[] = "Gerät wählen";
static const char DE_BT_NOTHING[] = "Nichts gefunden";
static const char DE_BT_AGAIN[] = "Erneut suchen";

// ===================================================================
// Literals (British English)
// ===================================================================

static const char EN_TITLE[] = "Menu";
static const char EN_STOP[] = "Stop playback";
static const char EN_START[] = "Start playback";
static const char EN_STATIONS_ALL[] = "Stations: all";
static const char EN_STATIONS_FAV[] = "Stations: favourites";
static const char EN_BT_SEARCH[] = "Find Bluetooth device";
static const char EN_WIFI[] = "Set up Wi-Fi";
static const char EN_FLIP[] = "Rotate display";
static const char EN_LANGUAGE[] = "Language: English";
static const char EN_BT_SCANNING[] = "Searching...";
static const char EN_BT_HINT1[] = "Put your speaker or headphones";
static const char EN_BT_HINT2[] = "into pairing mode now.";
static const char EN_BT_CHOOSE[] = "Choose device";
static const char EN_BT_NOTHING[] = "Nothing found";
static const char EN_BT_AGAIN[] = "Search again";

// ===================================================================
// Pointer table [key][language]
// ===================================================================

static const char *const MENU_TABLE[][LANG_COUNT] = {
    { DE_TITLE, EN_TITLE },
    { DE_STOP, EN_STOP },
    { DE_START, EN_START },
    { DE_STATIONS_ALL, EN_STATIONS_ALL },
    { DE_STATIONS_FAV, EN_STATIONS_FAV },
    { DE_BT_SEARCH, EN_BT_SEARCH },
    { DE_WIFI, EN_WIFI },
    { DE_FLIP, EN_FLIP },
    { DE_LANGUAGE, EN_LANGUAGE },
    { DE_BT_SCANNING, EN_BT_SCANNING },
    { DE_BT_HINT1, EN_BT_HINT1 },
    { DE_BT_HINT2, EN_BT_HINT2 },
    { DE_BT_CHOOSE, EN_BT_CHOOSE },
    { DE_BT_NOTHING, EN_BT_NOTHING },
    { DE_BT_AGAIN, EN_BT_AGAIN }
};

_Static_assert(sizeof(MENU_TABLE) / sizeof(MENU_TABLE[0]) == MENU_KEY_COUNT,
               "MENU_TABLE / MenuKey out of sync");

// Fallback for the unlikely case of a missing entry
static const char EMPTY_STR[] = "";

// ===================================================================
// Lookup function (called by I18n.c)
// ===================================================================

/**
 * @brief Returns the localised text for a key and a language
 */
const char *i18n_getMenu(MenuKey key, LangIndex lang)
{
    const size_t idx = I18N_KEY_INDEX(key);
    if (I18N_KEY_MODULE(key) != I18N_MODULE_MENU || idx >= MENU_KEY_COUNT)
        return EMPTY_STR;

    size_t li = (size_t)lang;
    if (li >= LANG_COUNT)
        li = 0;

    const char *p = MENU_TABLE[idx][li];
    if (!p && li != 0)
        p = MENU_TABLE[idx][0];
    return p ? p : EMPTY_STR;
}

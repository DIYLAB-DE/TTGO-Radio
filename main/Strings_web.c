// Copyright (C) 2026 DIYLAB-DE
// This file is part of TTGO-Radio, licensed under the GNU General Public License version 3, see LICENSE. Additional permissions under section 7 apply, see ADDITIONAL-PERMISSION.md.

#include "Strings_web.h"
#include "I18n.h"

// ===================================================================
// Literals (German)
// ===================================================================

static const char DE_SLOT_SHORT[] = "Platz %d: Kurzname fehlt oder ist zu lang";
static const char DE_SLOT_NAME[] = "Platz %d: Name fehlt oder ist zu lang";
static const char DE_SLOT_URL[] = "Platz %d: Adresse fehlt oder ist zu lang";
static const char DE_SLOT_SCHEME[] = "Platz %d: Adresse muss mit http:// oder https:// beginnen";
static const char DE_SLOT_SPACE[] = "Platz %d: Adresse enthält Leerzeichen";
static const char DE_SLOT_CHARS[] = "Platz %d: ungültige Zeichen im Text";
static const char DE_SLOT_FAV[] = "Platz %d: Ein leerer Platz kann kein Favorit sein";
static const char DE_SLOT_FORMAT[] = "Platz %d: Angaben unvollständig oder ungültig";
static const char DE_LIST_SLOTS[] = "Die Liste muss genau %d Plätze haben";
static const char DE_STALE[] = "Die Senderliste wurde inzwischen geändert. Bitte neu laden.";
static const char DE_BAD_REQUEST[] = "Angaben unvollständig oder ungültig";
static const char DE_TOO_BIG[] = "Liste zu groß";
static const char DE_SAVE_FAILED[] = "Speichern fehlgeschlagen";
static const char DE_BAD_CMD[] = "Unbekanntes Kommando";
static const char DE_TOO_LONG[] = "Eingabe zu lang";
static const char DE_BAD_WIFI[] = "Netzwerkname oder Passwort ungültig (Passwort: 8 bis 63 Zeichen)";
static const char DE_SHOT_FAILED[] = "Das Bildschirmfoto hat nicht geklappt. Bitte noch einmal versuchen.";
static const char DE_FOREIGN[] = "Diese Anfrage kam von einer fremden Webseite und wurde abgelehnt.";

// ===================================================================
// Literals (British English)
// ===================================================================

static const char EN_SLOT_SHORT[] = "Slot %d: short name missing or too long";
static const char EN_SLOT_NAME[] = "Slot %d: name missing or too long";
static const char EN_SLOT_URL[] = "Slot %d: address missing or too long";
static const char EN_SLOT_SCHEME[] = "Slot %d: address must start with http:// or https://";
static const char EN_SLOT_SPACE[] = "Slot %d: address contains spaces";
static const char EN_SLOT_CHARS[] = "Slot %d: invalid characters in the text";
static const char EN_SLOT_FAV[] = "Slot %d: an empty slot cannot be a favourite";
static const char EN_SLOT_FORMAT[] = "Slot %d: details incomplete or invalid";
static const char EN_LIST_SLOTS[] = "The list must have exactly %d slots";
static const char EN_STALE[] = "The station list has been changed in the meantime. Please reload.";
static const char EN_BAD_REQUEST[] = "Details incomplete or invalid";
static const char EN_TOO_BIG[] = "List too large";
static const char EN_SAVE_FAILED[] = "Saving failed";
static const char EN_BAD_CMD[] = "Unknown command";
static const char EN_TOO_LONG[] = "Input too long";
static const char EN_BAD_WIFI[] = "Invalid network name or password (password: 8 to 63 characters)";
static const char EN_SHOT_FAILED[] = "The screenshot did not work. Please try again.";
static const char EN_FOREIGN[] = "This request came from another website and was rejected.";

// ===================================================================
// Pointer table [key][language]
// ===================================================================

static const char *const WEB_TABLE[][LANG_COUNT] = {
    { DE_SLOT_SHORT, EN_SLOT_SHORT },
    { DE_SLOT_NAME, EN_SLOT_NAME },
    { DE_SLOT_URL, EN_SLOT_URL },
    { DE_SLOT_SCHEME, EN_SLOT_SCHEME },
    { DE_SLOT_SPACE, EN_SLOT_SPACE },
    { DE_SLOT_CHARS, EN_SLOT_CHARS },
    { DE_SLOT_FAV, EN_SLOT_FAV },
    { DE_SLOT_FORMAT, EN_SLOT_FORMAT },
    { DE_LIST_SLOTS, EN_LIST_SLOTS },
    { DE_STALE, EN_STALE },
    { DE_BAD_REQUEST, EN_BAD_REQUEST },
    { DE_TOO_BIG, EN_TOO_BIG },
    { DE_SAVE_FAILED, EN_SAVE_FAILED },
    { DE_BAD_CMD, EN_BAD_CMD },
    { DE_TOO_LONG, EN_TOO_LONG },
    { DE_BAD_WIFI, EN_BAD_WIFI },
    { DE_SHOT_FAILED, EN_SHOT_FAILED },
    { DE_FOREIGN, EN_FOREIGN }
};

_Static_assert(sizeof(WEB_TABLE) / sizeof(WEB_TABLE[0]) == WEB_KEY_COUNT,
               "WEB_TABLE / WebKey out of sync");

// Fallback for the unlikely case of a missing entry
static const char EMPTY_STR[] = "";

// ===================================================================
// Lookup function (called by I18n.c)
// ===================================================================

/**
 * @brief Returns the localised text for a key and a language
 */
const char *i18n_getWeb(WebKey key, LangIndex lang)
{
    const size_t idx = I18N_KEY_INDEX(key);
    if (I18N_KEY_MODULE(key) != I18N_MODULE_WEB || idx >= WEB_KEY_COUNT)
        return EMPTY_STR;

    size_t li = (size_t)lang;
    if (li >= LANG_COUNT)
        li = 0;

    const char *p = WEB_TABLE[idx][li];
    if (!p && li != 0)
        p = WEB_TABLE[idx][0];
    return p ? p : EMPTY_STR;
}

// Copyright (C) 2026 DIYLAB-DE
// This file is part of TTGO-Radio, licensed under the GNU General Public License version 3, see LICENSE. Additional permissions under section 7 apply, see ADDITIONAL-PERMISSION.md.

#include "Strings_radio.h"
#include "I18n.h"

// ===================================================================
// Literals (German)
// ===================================================================

static const char DE_BT_NONE[] = "kein Gerät";
static const char DE_BT_SEARCHING[] = "sucht...";
static const char DE_NO_STATIONS[] = "Keine Sender";
static const char DE_VOLUME[] = "Lautstärke";
static const char DE_NO_WIFI[] = "Kein WLAN eingerichtet";
static const char DE_SETUP_RUNNING[] = "Einrichtung läuft";
static const char DE_WIFI_CONNECTING[] = "WLAN wird verbunden...";
static const char DE_NO_BT_CHOSEN[] = "Kein Bluetooth-Gerät";
static const char DE_WAITING_FOR[] = "Warte auf %s";
static const char DE_PAUSED[] = "Angehalten";
static const char DE_LOADING[] = "Lädt...";
static const char DE_CONNECTING[] = "Verbinde...";
static const char DE_BITRATE[] = "%d kbit/s MP3";
static const char DE_ERR_NOT_MP3[] = "Sender sendet kein MP3";
static const char DE_ERR_STATION[] = "Sender meldet Fehler";
static const char DE_ERR_LOST[] = "Verbindung getrennt";
static const char DE_ERR_ADDRESS[] = "Adresse ungültig";
static const char DE_ERR_NOT_FOUND[] = "Sender nicht gefunden";
static const char DE_ERR_UNREACHABLE[] = "Sender nicht erreichbar";
static const char DE_ERR_SILENT[] = "Sender liefert nichts";

// ===================================================================
// Literals (British English)
// ===================================================================

static const char EN_BT_NONE[] = "no device";
static const char EN_BT_SEARCHING[] = "searching...";
static const char EN_NO_STATIONS[] = "No stations";
static const char EN_VOLUME[] = "Volume";
static const char EN_NO_WIFI[] = "Wi-Fi not set up";
static const char EN_SETUP_RUNNING[] = "Setup in progress";
static const char EN_WIFI_CONNECTING[] = "Connecting to Wi-Fi...";
static const char EN_NO_BT_CHOSEN[] = "No Bluetooth device";
static const char EN_WAITING_FOR[] = "Waiting for %s";
static const char EN_PAUSED[] = "Stopped";
static const char EN_LOADING[] = "Loading...";
static const char EN_CONNECTING[] = "Connecting...";
static const char EN_BITRATE[] = "%d kbit/s MP3";
static const char EN_ERR_NOT_MP3[] = "Station sends no MP3";
static const char EN_ERR_STATION[] = "Station reports an error";
static const char EN_ERR_LOST[] = "Connection lost";
static const char EN_ERR_ADDRESS[] = "Invalid address";
static const char EN_ERR_NOT_FOUND[] = "Station not found";
static const char EN_ERR_UNREACHABLE[] = "Station unreachable";
static const char EN_ERR_SILENT[] = "Station sends nothing";

// ===================================================================
// Pointer table [key][language]
// ===================================================================

static const char *const RADIO_TABLE[][LANG_COUNT] = {
    { DE_BT_NONE, EN_BT_NONE },
    { DE_BT_SEARCHING, EN_BT_SEARCHING },
    { DE_NO_STATIONS, EN_NO_STATIONS },
    { DE_VOLUME, EN_VOLUME },
    { DE_NO_WIFI, EN_NO_WIFI },
    { DE_SETUP_RUNNING, EN_SETUP_RUNNING },
    { DE_WIFI_CONNECTING, EN_WIFI_CONNECTING },
    { DE_NO_BT_CHOSEN, EN_NO_BT_CHOSEN },
    { DE_WAITING_FOR, EN_WAITING_FOR },
    { DE_PAUSED, EN_PAUSED },
    { DE_LOADING, EN_LOADING },
    { DE_CONNECTING, EN_CONNECTING },
    { DE_BITRATE, EN_BITRATE },
    { DE_ERR_NOT_MP3, EN_ERR_NOT_MP3 },
    { DE_ERR_STATION, EN_ERR_STATION },
    { DE_ERR_LOST, EN_ERR_LOST },
    { DE_ERR_ADDRESS, EN_ERR_ADDRESS },
    { DE_ERR_NOT_FOUND, EN_ERR_NOT_FOUND },
    { DE_ERR_UNREACHABLE, EN_ERR_UNREACHABLE },
    { DE_ERR_SILENT, EN_ERR_SILENT }
};

_Static_assert(sizeof(RADIO_TABLE) / sizeof(RADIO_TABLE[0]) == RADIO_KEY_COUNT,
               "RADIO_TABLE / RadioKey out of sync");

// Fallback for the unlikely case of a missing entry
static const char EMPTY_STR[] = "";

// ===================================================================
// Lookup function (called by I18n.c)
// ===================================================================

/**
 * @brief Returns the localised text for a key and a language
 */
const char *i18n_getRadio(RadioKey key, LangIndex lang)
{
    const size_t idx = I18N_KEY_INDEX(key);
    if (I18N_KEY_MODULE(key) != I18N_MODULE_RADIO || idx >= RADIO_KEY_COUNT)
        return EMPTY_STR;

    size_t li = (size_t)lang;
    if (li >= LANG_COUNT)
        li = 0;

    const char *p = RADIO_TABLE[idx][li];
    if (!p && li != 0)
        p = RADIO_TABLE[idx][0];
    return p ? p : EMPTY_STR;
}

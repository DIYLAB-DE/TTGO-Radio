// Copyright (C) 2026 DIYLAB-DE
// This file is part of TTGO-Radio, licensed under the GNU General Public License version 3, see LICENSE. Additional permissions under section 7 apply, see ADDITIONAL-PERMISSION.md.

#ifndef STRINGS_RADIO_H
#define STRINGS_RADIO_H

#include <stddef.h>
#include <stdint.h>

#include "I18n.h"

/**
 * @brief Keys for user-visible texts of the main view
 *
 * Status bar, footer, volume and the playback messages. When adding a key, also extend the pointer table in `Strings_radio.c`. The `_Static_assert` there prevents the enum and the table from drifting apart.
 */
typedef enum
{
    RADIO_BT_NONE = I18N_KEY_BASE(I18N_MODULE_RADIO), ///< "no device"
    RADIO_BT_SEARCHING,                               ///< "searching..."
    RADIO_NO_STATIONS,                                ///< "No stations"
    RADIO_VOLUME,                                     ///< "Volume"
    RADIO_NO_WIFI,                                    ///< "Wi-Fi not set up"
    RADIO_SETUP_RUNNING,                              ///< "Setup in progress"
    RADIO_WIFI_CONNECTING,                            ///< "Connecting to Wi-Fi..."
    RADIO_NO_BT_CHOSEN,                               ///< "No Bluetooth device"
    RADIO_WAITING_FOR,                                ///< "Waiting for %s"
    RADIO_PAUSED,                                     ///< "Stopped"
    RADIO_LOADING,                                    ///< "Loading..."
    RADIO_CONNECTING,                                 ///< "Connecting..."
    RADIO_BITRATE,                                    ///< "%d kbit/s MP3"
    RADIO_ERR_NOT_MP3,                                ///< "Station sends no MP3"
    RADIO_ERR_STATION,                                ///< "Station reports an error"
    RADIO_ERR_LOST,                                   ///< "Connection lost"
    RADIO_ERR_ADDRESS,                                ///< "Invalid address"
    RADIO_ERR_NOT_FOUND,                              ///< "Station not found"
    RADIO_ERR_UNREACHABLE,                            ///< "Station unreachable"
    RADIO_ERR_SILENT,                                 ///< "Station sends nothing"

    RADIO_KEY_END ///< end marker for sanity checks
} RadioKey;

/**
 * @brief Number of keys in this module
 */
#define RADIO_KEY_COUNT ((size_t)(RADIO_KEY_END - I18N_KEY_BASE(I18N_MODULE_RADIO)))

#endif // STRINGS_RADIO_H

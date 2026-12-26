// Copyright (C) 2026 DIYLAB-DE
// This file is part of TTGO-Radio, licensed under the GNU General Public License version 3, see LICENSE. Additional permissions under section 7 apply, see ADDITIONAL-PERMISSION.md.

#ifndef SETTINGS_H
#define SETTINGS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"

// Permanently stored values: volume, station, picture position, brightness, language and Bluetooth device in NVS, the station list in the partition `stations`

#define STATIONS_MAX      70  ///< number of fixed slots in the station list, slots may be empty
#define STATION_SHORT_MAX 24  ///< space for a short name including the terminator
#define STATION_NAME_MAX  64  ///< space for a station name including the terminator
#define STATION_URL_MAX   256 ///< space for a station address including the terminator

#define STATIONS_LINE_MAX (STATION_SHORT_MAX + STATION_NAME_MAX + STATION_URL_MAX + 2) ///< longest line of the station list: three texts with one tab each, favourite, line end
#define STATIONS_TEXT_MAX (STATIONS_MAX * STATIONS_LINE_MAX)                           ///< greatest length of the station list as text
#define STATIONS_TEXT_MIN (STATIONS_MAX * 5 - 1)                                       ///< smallest length: empty slots only, without the last line end

#define BRIGHTNESS_MIN 5   ///< lowest display brightness in per cent, the display cannot be set completely dark
#define BRIGHTNESS_MAX 100 ///< highest display brightness in per cent

/**
 * @brief Loads the stored values
 *
 * Without a stored station list the built-in default list applies. A station list that is still in NVS is moved to the partition once.
 */
void settings_init(void);

/**
 * @brief Returns the stored volume
 */
int settings_volume(void);

/**
 * @brief Stores the volume
 */
void settings_set_volume(int v);

/**
 * @brief Returns the slot of the most recently selected station, from 0
 *
 * After start-up it always points to a used slot.
 */
int settings_station(void);

/**
 * @brief Stores the slot of the selected station
 */
void settings_set_station(int idx);

/**
 * @brief Returns whether next and previous are to step through the favourites only
 *
 * Only has an effect while there are favourites, the caller checks that with `stations_favourites()`.
 */
bool settings_fav_only(void);

/**
 * @brief Stores whether next and previous are to step through the favourites only
 */
void settings_set_fav_only(bool on);

/**
 * @brief Returns whether the picture is rotated by 180 degrees
 */
bool settings_flip(void);

/**
 * @brief Stores the position of the picture
 */
void settings_set_flip(bool flip);

/**
 * @brief Returns the display brightness
 * @return Per cent, always from `BRIGHTNESS_MIN` to `BRIGHTNESS_MAX`
 */
int settings_brightness(void);

/**
 * @brief Stores the display brightness
 * @param percent Brightness in per cent, limited to `BRIGHTNESS_MIN` to `BRIGHTNESS_MAX`
 */
void settings_set_brightness(int percent);

/**
 * @brief Returns the language of the display and the web interface
 * @return "de" or "en"
 */
const char *settings_ui_language(void);

/**
 * @brief Stores the language of the display and the web interface
 * @param code "de" or "en"
 */
void settings_set_ui_language(const char *code);

/**
 * @brief Returns the stored Bluetooth device
 * @param bda Destination for the device address
 * @param name Destination for the name, may be NULL
 * @param name_max Size of `name`
 * @return false if no device is stored
 */
bool settings_bt_peer(uint8_t bda[6], char *name, size_t name_max);

/**
 * @brief Stores the selected Bluetooth device
 */
void settings_set_bt_peer(const uint8_t bda[6], const char *name);

/**
 * @brief Deletes the stored Bluetooth device
 */
void settings_clear_bt_peer(void);

// Station list: STATIONS_MAX fixed slots, one line per slot in the form "short name<TAB>name<TAB>address<TAB>0|1<LF>", the last field marks a favourite. An empty slot is "<TAB><TAB><TAB>0<LF>".

/**
 * @brief Returns the revision of the current station list
 *
 * Increases by 1 with every save. 0 means that no list has ever been saved.
 */
uint32_t stations_rev(void);

/**
 * @brief Returns the number of used slots
 * @return At least 1, there is no list without stations
 */
int stations_count(void);

/**
 * @brief Returns the number of favourites
 */
int stations_favourites(void);

/**
 * @brief Returns the number of a station from 0, not counting empty slots
 * @param slot Slot from 0
 * @param favs true counts only the favourites
 * @return -1 if the slot itself does not count
 */
int stations_position(int slot, bool favs);

/**
 * @brief Finds the next used slot, wrapping around at the end of the list
 * @param slot Slot from 0 where the search starts
 * @param dir 1 forwards, -1 backwards
 * @param favs true searches only among the favourites
 * @return Slot that was found, or `slot` if there is no other
 */
int stations_step(int slot, int dir, bool favs);

/**
 * @brief Returns a station
 * @param slot Slot from 0
 * @param name Destination for the name, may be NULL
 * @param name_max Size of `name`
 * @param url Destination for the address, may be NULL
 * @param url_max Size of `url`
 * @return false if the slot does not exist or is empty
 */
bool stations_get(int slot, char *name, size_t name_max, char *url, size_t url_max);

/**
 * @brief Returns the short name of a station
 * @param slot Slot from 0
 * @param dst Destination, STATION_SHORT_MAX bytes are always enough
 * @param max Size of `dst`
 * @return false if the slot does not exist or is empty, `dst` is then left unchanged
 */
bool stations_short(int slot, char *dst, size_t max);

/**
 * @brief Returns the current station list as text
 * @param len Destination for the length
 * @return Text in flash with exactly `STATIONS_MAX` lines, not null-terminated
 *
 * Valid until the next list is saved. Call it only from the task that saves the lists.
 */
const char *stations_text(size_t *len);

// Saving: The new list is built in the free bank of the partition, the current one remains untouched until `stations_activate()`. All functions involved return ESP_OK, ESP_ERR_INVALID_ARG for invalid data, ESP_ERR_INVALID_STATE for an outdated revision or ESP_FAIL if the flash fails. `stations_error_text()` gives the reason. They wait for the flash and may only be called from a single task.

/**
 * @brief Begins to replace the whole list
 * @param rev Revision the new list is based on
 * @param len Length of the new list in bytes
 *
 * The text then follows in pieces of any size with `stations_replace_add()`, `stations_replace_end()` completes it. An aborted operation needs no completion.
 */
esp_err_t stations_replace_begin(uint32_t rev, size_t len);

/**
 * @brief Accepts the next piece of the new list
 * @param data Text, may be split at any position
 * @param len Length of the piece
 */
esp_err_t stations_replace_add(const char *data, size_t len);

/**
 * @brief Completes the new list and verifies the bank that was written
 *
 * A list without stations results in the default list.
 */
esp_err_t stations_replace_end(void);

/**
 * @brief Saves the list in a new order
 * @param rev Revision the order refers to
 * @param from For each new slot the previous slot from 0, each exactly once
 */
esp_err_t stations_sort(uint32_t rev, const uint8_t from[STATIONS_MAX]);

/**
 * @brief Saves a single slot
 * @param rev Revision the change is based on
 * @param slot Slot from 0
 * @param line Line for this slot without the line end
 * @param len Length of the line
 */
esp_err_t stations_put(uint32_t rev, int slot, const char *line, size_t len);

/**
 * @brief Returns the reason why the last save failed
 * @param dst Destination for the text in the selected language
 * @param max Size of `dst`
 */
void stations_error_text(char *dst, size_t max);

/**
 * @brief What a new list has changed about the selected station
 */
typedef enum
{
    STATION_SAME,    ///< same address, slot and name may be new
    STATION_NEW_URL, ///< still in the list, with a new address
    STATION_GONE     ///< no longer in the list
} station_change_t;

/**
 * @brief Switches to the most recently saved list
 * @param slot Selected slot in the previous list
 * @param change Destination: what has changed about the selected station
 * @return Slot of the selected station in the new list. If the station is gone, the same slot or, if that is empty, the next used one
 *
 * Sorting and changing single slots leave no doubt about which station is which. In a replaced list, the station with the same address counts as the same one, otherwise the one with the same name. Does nothing if no new list has been saved.
 */
int stations_activate(int slot, station_change_t *change);

#endif // SETTINGS_H

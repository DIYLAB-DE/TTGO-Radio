// Copyright (C) 2026 DIYLAB-DE
// This file is part of TTGO-Radio, licensed under the GNU General Public License version 3, see LICENSE. Additional permissions under section 7 apply, see ADDITIONAL-PERMISSION.md.

#ifndef APP_H
#define APP_H

#include <stdbool.h>
#include <stdint.h>

// Controller: buttons, views, playback rules. Every way of operating the radio (buttons, web interface, console, keys on the speaker) sends its events here. Only the controller task changes the state.

/**
 * @brief Events for the controller
 *
 * Some events carry a value, which is passed to `app_post()` as `arg`.
 */
typedef enum
{
    EV_NONE,
    EV_NEXT,             ///< next station or next favourite
    EV_PREV,             ///< previous station or previous favourite
    EV_PLAY_INDEX,       ///< arg = slot from 0, an empty slot changes nothing
    EV_PLAY,             ///< start playback
    EV_STOP,             ///< stop playback
    EV_TOGGLE,           ///< toggle playback
    EV_VOLUME,           ///< arg = new volume
    EV_FLIP,             ///< rotate the picture by 180 degrees
    EV_BRIGHTNESS,       ///< arg = display brightness in per cent
    EV_FAV_ONLY,         ///< arg = 1: next and previous step through the favourites only, 0: through all stations
    EV_LANGUAGE,         ///< arg = 0 German, 1 English
    EV_SETUP_START,      ///< start setup through the access point
    EV_SETUP_STOP,       ///< leave setup
    EV_BT_SCAN,          ///< search for Bluetooth devices
    EV_BT_SELECT,        ///< arg = index in the search results
    EV_BT_FORGET,        ///< forget the selected Bluetooth device
    EV_BT_VOLUME,        ///< the Bluetooth device has confirmed a volume, its volume was changed on the device, or its control channel has changed
    EV_STATIONS_CHANGED, ///< switch to the newly saved station list, only through `app_stations_saved()`
    EV_BUTTON,           ///< arg = BTN_..., simulates a button from the console
    EV_LCD_TEST,         ///< show the test pattern
    EV_TEST_SINK,        ///< arg = 1 on, 0 off: play without a Bluetooth device, for diagnostics only
    EV_SHOT_READ,        ///< read rows for the screenshot, only through `app_screenshot_read()`
    EV_SHOT_END,         ///< abort the screenshot, only through `app_screenshot_end()`
    EV_RESTART,          ///< restart
} app_event_t;

/**
 * @brief Button actions for `EV_BUTTON`
 */
enum
{
    BTN_TOP_SHORT,    ///< upper button, short press
    BTN_BOTTOM_SHORT, ///< lower button, short press
    BTN_TOP_HOLD,     ///< upper button held
    BTN_BOTTOM_HOLD,  ///< lower button held
    BTN_BOTH          ///< both buttons together
};

/**
 * @brief Starts the controller task
 *
 * Must be called after `radio_init()`, `bt_audio_init()` and `net_init()`.
 */
void app_start(void);

/**
 * @brief Sends an event to the controller
 * @param ev Event
 * @param arg Value that belongs to the event, otherwise 0
 *
 * May be called from any task and does not block. If the queue is full, the event is lost.
 */
void app_post(app_event_t ev, int arg);

/**
 * @brief Returns the slot of the selected station, from 0
 */
int app_station(void);

/**
 * @brief Makes the controller switch to the newly saved station list
 *
 * Returns once the new list is in effect and the selected station has its slot in it. Events posted earlier still act on the old list. Waits for the controller and may only be called from the task that saved the list.
 */
void app_stations_saved(void);

/**
 * @brief Returns the volume from 0 to `VOLUME_MAX`
 */
int app_volume(void);

/**
 * @brief Returns whether playback is wanted
 * @return true even while Wi-Fi or the Bluetooth device is not connected
 */
bool app_want_play(void);

/**
 * @brief Returns whether the test sink is active in place of a Bluetooth device
 */
bool app_test_sink(void);

#define APP_SHOT_ROWS 3 ///< rows per block of the screenshot, divides LCD_HEIGHT without remainder

/**
 * @brief Reads one block of the screenshot from the display
 * @param block Number from 0, counted from the bottom edge of the picture upwards. Block 0 starts a new capture
 * @param px Destination for `APP_SHOT_ROWS` rows, bottom row first, in RGB565 with the low byte first
 * @return false if the controller does not answer, reading fails or the capture has ended in the meantime
 *
 * The display is frozen from block 0 to the last block, so all rows belong to the same picture. Buttons and playback keep working. If the next block is not requested within 2 s or the capture takes longer than 6 s, the controller releases the display on its own. Rotating the picture also ends the capture. Waits for the controller and may only be called from one task at a time.
 */
bool app_screenshot_read(int block, uint16_t *px);

/**
 * @brief Aborts the screenshot and releases the display
 *
 * Only needed if no further blocks are fetched after an error.
 */
void app_screenshot_end(void);

#endif // APP_H

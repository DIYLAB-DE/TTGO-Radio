// Copyright (C) 2026 DIYLAB-DE
// This file is part of TTGO-Radio, licensed under the GNU General Public License version 3, see LICENSE. Additional permissions under section 7 apply, see ADDITIONAL-PERMISSION.md.

#ifndef NET_H
#define NET_H

#include <stdbool.h>
#include <stdint.h>

// Wi-Fi: normal operation as a client of an existing network, setup through an access point of its own

/**
 * @brief State of the Wi-Fi
 */
typedef enum
{
    NET_OFF,        ///< not started or no network set up
    NET_CONNECTING, ///< joining the network
    NET_CONNECTED,  ///< joined, address received
    NET_AP          ///< setup mode with an access point of its own
} net_state_t;

/**
 * @brief Result of the attempt with new credentials
 */
typedef enum
{
    NET_TRY_NONE,    ///< no attempt started
    NET_TRY_RUNNING, ///< joining the network
    NET_TRY_OK,      ///< joined
    NET_TRY_FAILED   ///< rejected or network not found
} net_try_t;

/**
 * @brief A Wi-Fi network that was found
 */
typedef struct
{
    char ssid[33]; ///< name of the network
    int8_t rssi;   ///< signal strength in dBm
    bool secure;   ///< false for an open network
} net_ap_t;

/**
 * @brief Starts the Wi-Fi
 *
 * As a client if credentials are stored, otherwise as an access point for setup.
 */
void net_init(void);

/**
 * @brief Returns the state of the Wi-Fi
 */
net_state_t net_state(void);

/**
 * @brief Returns the signal strength in dBm
 * @return 0 while there is no connection
 */
int net_rssi(void);

/**
 * @brief Returns the radio's own address
 * @return Address as text or "" while none is assigned
 */
const char *net_ip(void);

/**
 * @brief Returns the name of the configured Wi-Fi network
 */
const char *net_ssid(void);

/**
 * @brief Returns whether credentials are stored
 */
bool net_has_credentials(void);

/**
 * @brief Switches to setup mode
 */
void net_start_ap(void);

/**
 * @brief Leaves setup mode and returns to normal operation
 */
void net_stop_ap(void);

/**
 * @brief Returns the name of the access point
 *
 * The access point is open and has no password.
 */
const char *net_ap_ssid(void);

/**
 * @brief Returns the MAC address the radio uses to join a Wi-Fi network
 */
const char *net_mac(void);

/**
 * @brief Stores new credentials and tries them out
 * @param ssid Name of the network
 * @param pass Password, "" for an open network
 *
 * Starts joining the network at once. In setup mode, `net_try_state()` returns the result.
 */
void net_try_credentials(const char *ssid, const char *pass);

/**
 * @brief Returns the result of the last attempt with new credentials
 */
net_try_t net_try_state(void);

/**
 * @brief Searches for Wi-Fi networks nearby
 * @param out Destination for the results
 * @param max Number of entries in `out`
 * @return Number of networks found
 *
 * Blocks for 2 to 3 seconds.
 */
int net_scan(net_ap_t *out, int max);

#endif // NET_H

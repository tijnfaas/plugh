// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Wi-Fi radio: finding networks and connecting to one.
//
// PLUGH keeps Wi-Fi out of the flash memory completely: the driver stores
// nothing there, so the settings area (nvs) that MeshCore uses is never
// touched. Passwords are kept by wifi_store.h, on the SD card.

#pragma once

#include <stdbool.h>

// Room for the name of a network and for a password, including the closing
// zero. These are the longest Wi-Fi allows.
#define WIFI_SSID_BYTES         33
#define WIFI_PASSWORD_BYTES     65

// Room for an address such as "192.168.178.123", including the closing zero.
#define WIFI_ADDRESS_BYTES      16

typedef struct {
    char ssid[WIFI_SSID_BYTES];
    int signal_dbm;             // strength of the signal; closer to 0 is stronger
    bool secured;               // needs a password
} wifi_network_t;

typedef enum {
    WIFI_RESULT_CONNECTED,
    WIFI_RESULT_WRONG_PASSWORD,
    WIFI_RESULT_NOT_FOUND,      // the network is not in range (any more)
    WIFI_RESULT_FAILED,         // any other reason, among them no answer in time
} wifi_result_t;

// Switches the radio on. Returns false when that is not possible. Does
// nothing when it is already on.
bool wifi_start(void);

// Switches the radio off, ending any connection.
void wifi_stop(void);

// Looks for networks; this takes a few seconds. Fills `networks` with at
// most `maximum` of them, the strongest first, each name once. Networks
// that hide their name are left out. Returns how many were found, or -1
// when looking failed.
int wifi_scan(wifi_network_t *networks, int maximum);

// Connects to a network; this takes up to about fifteen seconds. Pass an
// empty password for a network without one. An existing connection is
// ended first.
wifi_result_t wifi_connect(const char *ssid, const char *password);

// Ends the connection, when there is one. The radio stays on.
void wifi_disconnect(void);

// True while there is a connection with an address.
bool wifi_is_connected(void);

// The network PLUGH is connected to and the address of the M9 on it. Empty
// strings when there is no connection.
const char *wifi_connected_ssid(void);
const char *wifi_address(void);

// SPDX-License-Identifier: GPL-3.0-or-later
//
// Finding a remembered Wi-Fi network in range. See wifi_auto.h.

#include "wifi_auto.h"

#include <string.h>

#include "wifi.h"
#include "wifi_store.h"

// Most networks in range that are considered.
#define NETWORKS_MAXIMUM    20

bool wifi_auto_find(char *ssid, char *password)
{
    static wifi_network_t networks[NETWORKS_MAXIMUM];

    // The scan gives the strongest network first.
    int count = wifi_scan(networks, NETWORKS_MAXIMUM);
    for (int i = 0; i < count; i++) {
        if (wifi_store_find(networks[i].ssid, password)) {
            strcpy(ssid, networks[i].ssid);
            return true;
        }
    }
    return false;
}

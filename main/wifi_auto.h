// SPDX-License-Identifier: GPL-3.0-or-later
//
// Finding a Wi-Fi network to connect to without asking the player: one
// that is in range and whose password is remembered.

#pragma once

#include <stdbool.h>

// Looks for networks; this takes a few seconds. Fills `ssid`, a buffer of
// WIFI_SSID_BYTES, and `password`, a buffer of WIFI_PASSWORD_BYTES (see
// wifi.h), with the strongest network in range that is remembered (see
// wifi_store.h), and returns true. Returns false when there is none, or
// when looking failed.
bool wifi_auto_find(char *ssid, char *password);

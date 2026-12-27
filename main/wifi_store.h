// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Wi-Fi networks the player has connected to, with their passwords.
//
// They are kept on the SD card in /sdcard/plugh/wifi.txt, one network per
// line: the name, a tab, the password. The passwords are not encrypted:
// anyone who has the device can read them.

#pragma once

#include <stdbool.h>

// Looks up the password of a remembered network. Fills `password`, a buffer
// of WIFI_PASSWORD_BYTES (see wifi.h), and returns true when the network is
// remembered. The password of a network without one is the empty string.
bool wifi_store_find(const char *ssid, char *password);

// Remembers a network, replacing what was remembered for that name. When
// there is no room for another network, the one remembered longest ago is
// dropped. Returns false when the card cannot be written.
bool wifi_store_remember(const char *ssid, const char *password);

// Forgets a network. Does nothing when it is not remembered.
void wifi_store_forget(const char *ssid);

// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Wi-Fi screen: where the player chooses a network and types its
// password.

#pragma once

#include "ui.h"

// Looks for networks, shows them and connects to the one the player
// chooses. A password that works is remembered (see wifi_store.h), so that
// it is asked only once. Backspace on a remembered network forgets its
// password. Returns when the player leaves with the Back or the Home key,
// and tells which.
//
// Redraw the whole screen on return.
ui_left_t wifi_screen_show(void);

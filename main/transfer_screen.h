// SPDX-License-Identifier: GPL-3.0-or-later
//
// The transfer screen: shows the address of the transfer page and the code
// it asks for. The page can only be reached while this screen is open.

#pragma once

// Starts the transfer page, shows how to reach it, and stops the page when
// the player leaves with the Map key. Tells the player to connect first
// when there is no Wi-Fi connection.
//
// Redraw the whole screen on return. The stories on the card may have
// changed.
void transfer_screen_show(void);

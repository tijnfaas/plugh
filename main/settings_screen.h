// SPDX-License-Identifier: GPL-3.0-or-later
//
// The settings screen: where the player chooses the size of the text and
// the colours, and goes on to the Wi-Fi and transfer screens.

#pragma once

// Shows the settings and returns when the player leaves the screen. Up and
// Down move between the settings. Left and Right change the size of the
// text and the colours; a change shows at once and is remembered (see
// settings.h). Enter on Wi-Fi or Transfer opens that screen. The Map key
// leaves, and so does Enter on the other settings.
//
// The size of the text may have changed on return: redraw the whole screen.
void settings_screen_show(void);

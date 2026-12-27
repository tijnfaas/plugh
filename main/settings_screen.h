// SPDX-License-Identifier: GPL-3.0-or-later
//
// The settings screen: where the player chooses the size of the text and
// the colours.

#pragma once

// Shows the settings and returns when the player leaves the screen with
// Enter or the Map key. Up and Down move between the settings, Left and
// Right change the selected one. A change shows at once and is remembered
// (see settings.h).
//
// The size of the text may have changed on return: redraw the whole screen.
void settings_screen_show(void);

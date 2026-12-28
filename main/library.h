// SPDX-License-Identifier: GPL-3.0-or-later
//
// The library: the screen on which the player chooses a story.

#pragma once

#include <stdbool.h>

// Shows the stories on the SD card and waits until the player has chosen
// one. Fills `file_name`, a buffer of STORY_NAME_BYTES (see stories.h).
//
// Up and Down move through the list, a letter jumps to the next story that
// starts with it, Enter chooses. The Menu key opens the settings screen.
//
// When there are no stories it says how to add them, and waits until the
// player has done so and chosen one.
void library_choose(char *file_name);

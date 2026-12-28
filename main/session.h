// SPDX-License-Identifier: GPL-3.0-or-later
//
// A session: choosing a story when none is being played, and playing it.

#pragma once

#include <stdbool.h>

// Plays the story that was being played; when there is none, shows the
// library first. Returns when the story has ended.
//
// The interpreter cannot be started twice: restart the firmware to play
// again.
void session_run(void);

// True while a story is being played, false while the library is shown.
bool session_is_playing(void);

// Stops continuing with the story that is being played: the next session
// starts in the library. The story itself keeps its point to continue from.
void session_leave_story(void);

// Shows the menu of the story that is being played, in which the player
// changes the size of its text or leaves for the library. The size is
// remembered for this story. Returns true when the player wants to leave
// the story; call session_leave_story() and restart the firmware then.
// Otherwise the story draws its screen again and goes on.
//
// Call this from the task session_run() runs in. Does nothing, and returns
// false, when no story is being played.
bool session_show_story_menu(void);

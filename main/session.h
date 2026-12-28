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

// Changes the text of the story that is being played to the next size:
// large, medium, small, and large again. The story lays out its screen
// anew, and the size is remembered for this story. Call this from the task
// session_run() runs in. Does nothing when no story is being played.
void session_next_text_size(void);

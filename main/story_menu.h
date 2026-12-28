// SPDX-License-Identifier: GPL-3.0-or-later
//
// The menu of a story: opened with the Menu key while playing.

#pragma once

#include "m9_textscreen.h"

// What the player wants after the menu.
typedef enum {
    STORY_MENU_RESUME,      // go on with the story
    STORY_MENU_LEAVE,       // go to the library
} story_menu_choice_t;

// Shows the menu over the screen of the story `title` and returns what the
// player chose. Up and Down move between the lines, Left and Right change
// the size of the text, Enter on "To the library" leaves the story. The
// Back and Menu keys go on with the story; the Home key leaves it.
//
// `*text_size` is the size of the text of the story. The menu changes the
// screen to the size the player chooses and stores that size there.
//
// The screen of the story is gone on return: have the story draw it again.
story_menu_choice_t story_menu_show(const char *title, m9_text_size_t *text_size);

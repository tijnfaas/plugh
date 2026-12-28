// SPDX-License-Identifier: GPL-3.0-or-later
//
// A session: one run of the firmware, from the choice of a story to its end.
// See session.h.
//
// The interpreter keeps its state in global variables and cannot be started
// a second time. So a session plays exactly one story, and everything that
// needs another story (leaving for the library, the end of the story) ends in
// a restart of the firmware. What is being played is kept on the SD card (see
// stories.h), which is how the next start knows whether to show the library
// or to go straight on with a story.

#include "session.h"

#include <stdio.h>
#include <string.h>

#include "bocfel_run.h"
#include "curses.h"
#include "library.h"
#include "m9_textscreen.h"
#include "settings.h"
#include "stories.h"
#include "story_menu.h"
#include "wifi.h"

static bool s_playing;

// Where the settings of the story that is being played are kept, and the
// size of its text.
static char s_story_settings_path[STORY_PATH_BYTES];
static m9_text_size_t s_text_size;

// The name of that story as the player knows it: its file name without the
// ending.
static char s_story_title[STORY_NAME_BYTES];

bool session_is_playing(void)
{
    return s_playing;
}

void session_leave_story(void)
{
    stories_clear_last_played();
}

// Gives the screen the size of text `size`.
static void apply_text_size(m9_text_size_t size)
{
    s_text_size = size;
    m9_textscreen_set_size(size);
    // Makes the new numbers of rows and columns known to curses.
    initscr();
}

bool session_show_story_menu(void)
{
    if (!s_playing) {
        return false;
    }

    m9_text_size_t size = s_text_size;
    story_menu_choice_t choice = story_menu_show(s_story_title, &size);
    if (size != s_text_size) {
        s_text_size = size;
        settings_set_story_text_size(s_story_settings_path, size);
    }
    if (choice == STORY_MENU_LEAVE) {
        return true;
    }

    // The menu was drawn over the story, and the size of the screen may be
    // another: the story lays out its screen again.
    bocfel_screen_size_changed();
    return false;
}

void session_run(void)
{
    char story[STORY_NAME_BYTES];

    if (!stories_last_played(story)) {
        library_choose(story);
        stories_set_last_played(story);
    }

    char story_path[STORY_PATH_BYTES];
    char autosave_path[STORY_PATH_BYTES];
    char save_folder[STORY_PATH_BYTES];
    stories_story_path(story, story_path);
    stories_autosave_path(story, autosave_path);
    if (!stories_save_folder(story, save_folder)) {
        printf("Playing %s without a place to save.\n", story);
    }

    snprintf(s_story_title, sizeof(s_story_title), "%s", story);
    char *dot = strrchr(s_story_title, '.');
    if (dot != NULL && dot != s_story_title) {
        *dot = '\0';
    }

    // A story can have a size of text of its own.
    stories_settings_path(story, s_story_settings_path);
    apply_text_size(settings_story_text_size(s_story_settings_path));

    // The radio is only on in the library and the settings: playing needs
    // no network, and the interpreter needs the memory.
    wifi_stop();

    printf("Playing %s\n", story);
    s_playing = true;
    bocfel_run(story_path, autosave_path, save_folder);
    s_playing = false;

    // The story has ended (the player quit): next time, choose again.
    session_leave_story();
}

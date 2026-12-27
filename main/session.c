// SPDX-License-Identifier: GPL-3.0-or-later

#include "session.h"

#include <stdio.h>

#include "bocfel_run.h"
#include "library.h"
#include "stories.h"
#include "wifi.h"

static bool s_playing;

bool session_is_playing(void)
{
    return s_playing;
}

void session_leave_story(void)
{
    stories_clear_last_played();
}

bool session_run(void)
{
    char story[STORY_NAME_BYTES];

    if (!stories_last_played(story)) {
        if (!library_choose(story)) {
            return false;
        }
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

    // The radio is only on in the library and the settings: playing needs
    // no network, and the interpreter needs the memory.
    wifi_stop();

    printf("Playing %s\n", story);
    s_playing = true;
    bocfel_run(story_path, autosave_path, save_folder);
    s_playing = false;

    // The story has ended (the player quit): next time, choose again.
    session_leave_story();
    return true;
}

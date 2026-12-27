// SPDX-License-Identifier: GPL-3.0-or-later
//
// The stories on the SD card and the files that belong to them.
//
//   /sdcard/plugh/games/<story file>            the stories
//   /sdcard/plugh/saves/<story file>/           everything saved for a story
//   /sdcard/plugh/saves/<story file>/autosave   where play stopped
//   /sdcard/plugh/last-story.txt                the story that is being played
//
// A story is identified by the name of its file, for example "Advent.z5".

#pragma once

#include <stdbool.h>
#include <stddef.h>

// Room for the name of a story file, including the closing zero. Files with
// a longer name are not listed.
#define STORY_NAME_BYTES    64

// Room for the path of any file this module names.
#define STORY_PATH_BYTES    192

// Most stories the library lists. More files than this are not shown.
#define STORIES_MAXIMUM     200

typedef struct {
    char file_name[STORY_NAME_BYTES];
    bool in_progress;           // there is a point to continue from
} story_t;

// Creates the folders and copies the built-in stories that are not on the
// card yet. Returns false when the card cannot be written.
bool stories_prepare(void);

// Lists the stories in the games folder, sorted by name. Returns a list of
// `*count` stories that the caller releases with free(), or NULL when there
// are none or there is no memory for the list; `*count` is then 0.
story_t *stories_list(size_t *count);

// True when the games folder has a story with this file name.
bool stories_exists(const char *file_name);

// The paths that belong to a story. Each fills `path`, a buffer of
// STORY_PATH_BYTES. stories_save_folder() also creates the folder.
void stories_story_path(const char *file_name, char *path);
void stories_autosave_path(const char *file_name, char *path);
bool stories_save_folder(const char *file_name, char *path);

// The story that is being played: the one to continue with after the
// device was off. stories_last_played() fills `file_name`, a buffer of
// STORY_NAME_BYTES, and returns false when there is none or it is gone.
bool stories_last_played(char *file_name);
bool stories_set_last_played(const char *file_name);
void stories_clear_last_played(void);

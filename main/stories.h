// SPDX-License-Identifier: GPL-3.0-or-later
//
// The stories on the SD card and the files that belong to them.
//
//   /sdcard/plugh/games/<story file>            the stories
//   /sdcard/plugh/saves/<story file>/           everything saved for a story
//   /sdcard/plugh/saves/<story file>/autosave   where play stopped
//   /sdcard/plugh/saves/<story file>/settings.txt   settings of this story
//   /sdcard/plugh/last-story.txt                the story that is being played
//   /sdcard/plugh/upload.tmp                    a story while it is received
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
    unsigned long size_bytes;
    bool in_progress;           // there is a point to continue from
} story_t;

// How a change to the stories went.
typedef enum {
    STORIES_OK,
    STORIES_BAD_NAME,           // not a name a story file can have
    STORIES_NOT_FOUND,          // there is no story of that name
    STORIES_EXISTS,             // there already is a story of the new name
    STORIES_FAILED,             // the card could not be changed
} stories_result_t;

// Creates the folders. The first time, when there is no games folder yet,
// it also copies the built-in stories to it; later the games folder is the
// player's to manage. Returns false when the card cannot be written.
bool stories_prepare(void);

// True when `file_name` is a name a story file can have: one of the kinds
// of file the interpreter plays, short enough, not hidden, and made of
// characters that are safe in a file name and on a web page. A name with a
// folder in it is never valid.
bool stories_is_valid_name(const char *file_name);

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
void stories_settings_path(const char *file_name, char *path);
bool stories_save_folder(const char *file_name, char *path);

// The story that is being played: the one to continue with after the
// device was off. stories_last_played() fills `file_name`, a buffer of
// STORY_NAME_BYTES, and returns false when there is none or it is gone.
bool stories_last_played(char *file_name);
bool stories_set_last_played(const char *file_name);
void stories_clear_last_played(void);

// Receiving a story takes two steps. Write the bytes to the file named by
// stories_upload_path(), which fills `path`, a buffer of STORY_PATH_BYTES.
// Then stories_accept_upload() makes that file the story `file_name`,
// replacing a story of that name (its saved files stay), or
// stories_discard_upload() throws the file away.
void stories_upload_path(char *path);
stories_result_t stories_accept_upload(const char *file_name);
void stories_discard_upload(void);

// Deletes a story and everything saved for it.
stories_result_t stories_delete(const char *file_name);

// Gives a story another file name. What was saved for it goes along.
stories_result_t stories_rename(const char *file_name, const char *new_name);

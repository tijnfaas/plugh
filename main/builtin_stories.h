// SPDX-License-Identifier: GPL-3.0-or-later
//
// The stories that are built into the firmware.
//
// Every story file in the assets/ folder of the project is built in; the
// build generates the table (see CMakeLists.txt). At start-up PLUGH copies
// the ones that are not on the SD card yet to the games folder.

#pragma once

#include <stdint.h>

typedef struct {
    const char *file_name;      // name of the file in the games folder
    const uint8_t *start;       // first byte of the story
    const uint8_t *end;         // one past the last byte
} builtin_story_t;

// The built-in stories. The entry after the last one has a NULL file name.
extern const builtin_story_t BUILTIN_STORIES[];

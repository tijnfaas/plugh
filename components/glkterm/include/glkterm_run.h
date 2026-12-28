// SPDX-License-Identifier: GPL-3.0-or-later
//
// Runs a Glk program on the M9 text screen.

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

// Starts GlkTerm with the given command line, as if it were started from a
// terminal: `arguments[0]` is the program name, the rest are GlkTerm options
// and the arguments of the Glk program (for an interpreter: the story file).
// `argument_count` is the number of entries.
//
// GlkTerm then calls the Glk program linked into the firmware, through its
// glkunix_startup_code() and glk_main() functions.
//
// Returns when the Glk program ends. Call this at most once per start of
// the firmware.
void glkterm_run(int argument_count, char **arguments);

// Call before glkterm_run() to name the folder in which the files the
// player saves are kept. Without it, or with NULL, they are kept next to
// the game file. A path of 200 characters or more is ignored.
void glkterm_set_save_folder(const char *path);

// Call before glkterm_run() to show the text that is printed before the
// first input without stopping after each page: the screen then starts at
// the end of that text. Meant for resuming a story, when that text is a
// replay of what the player has already read.
void glkterm_skip_first_page_breaks(void);

// Call before glkterm_run() to keep what the Glk program draws in its grid
// window (a status line, a box, a menu) in the file at `path`. The file is
// brought up to date every time the program waits for input. With `restore`
// not zero, what the file holds is put back in the grid window when the
// program waits for input for the first time: use that when the program
// resumes from a saved state of its own, which does not include the screen.
// Pass NULL as path to keep nothing. A path of 200 characters or more is
// ignored.
void glkterm_keep_grid(const char *path, int restore);

// Tells GlkTerm that the screen has got another number of rows or columns
// (LINES and COLS of curses must already say so). The next time GlkTerm
// waits for a key and gets none, it lays out its windows again and tells
// the Glk program. Call this from the task GlkTerm runs in.
void glkterm_screen_size_changed(void);

#ifdef __cplusplus
}
#endif

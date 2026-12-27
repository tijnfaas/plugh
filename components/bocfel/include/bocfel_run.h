// SPDX-License-Identifier: GPL-3.0-or-later
//
// Runs a Z-machine story with the Bocfel interpreter.

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

// Plays the story file at `story_path` on the M9 text screen, and returns
// when the story ends.
//
// `autosave_path` names a file in which the interpreter keeps the state of
// the story. It is rewritten every time the story waits for input. When the
// file exists at the start, the story continues from it and the recent text
// is shown again. Pass NULL to play without this.
//
// Call this at most once per start of the firmware: the interpreter keeps
// its state in global variables and cannot be started a second time.
void bocfel_run(const char *story_path, const char *autosave_path);

#ifdef __cplusplus
}
#endif

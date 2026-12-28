// SPDX-License-Identifier: GPL-3.0-or-later
//
// Keeps the autosave of a story usable when the power fails while it is
// being written.
//
// Bocfel, as changed for PLUGH (see README.md), writes a new autosave to a
// file of its own, "<autosave>.new", and puts it in the place of the old
// one only when it is complete. Whenever the power fails, one of the two
// files is a complete autosave. autosave_guard_recover() finds it.

#pragma once

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// The ending of the name of the file a new autosave is written to.
#define AUTOSAVE_NEW_SUFFIX     ".new"

// Call before the interpreter starts. Leaves the newest complete autosave
// at `autosave_path` and removes what is left of an interrupted write.
// Returns true when there is an autosave to continue from.
bool autosave_guard_recover(const char *autosave_path);

#ifdef __cplusplus
}
#endif

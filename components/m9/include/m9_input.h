// SPDX-License-Identifier: GPL-3.0-or-later
//
// Keys of the M9 that the text screen does not use for typing.

#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Called for a key that has no meaning as text or for editing a line (for
// example the Chat key). `code` is one of the M9_KEY_* values of
// m9_keyboard.h.
typedef void (*m9_special_key_handler_t)(uint8_t code);

// Sets the function that receives those keys. Pass NULL for none.
void m9_input_set_special_key_handler(m9_special_key_handler_t handler);

// Chooses what happens with the Menu, Back and Home keys. When `report` is
// true getch() returns them as KEY_M9_MENU, KEY_M9_BACK and KEY_M9_HOME (see
// curses.h), for a screen that handles them itself. Otherwise they go to
// the special key handler, like the other keys without a meaning as text.
void m9_input_report_screen_keys(bool report);

// SPDX-License-Identifier: GPL-3.0-or-later
//
// Keys of the M9 that the text screen does not use for typing.

#pragma once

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

#ifdef __cplusplus
}
#endif

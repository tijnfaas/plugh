// SPDX-License-Identifier: GPL-3.0-or-later
//
// A text console on the M9: output goes to the display, input comes from the
// keyboard. It can stand in for the standard input and output of a task, so
// that a program written for a terminal runs on the device unchanged.
//
//   - Output is wrapped at word boundaries.
//   - After a screenful of output without input, the console shows "[more]"
//     and waits for a key.
//   - Input is edited on one line: type, Backspace to correct, Enter to send.
//   - Everything is mirrored on the USB serial port, and characters typed
//     there count as keyboard input. This makes testing from a computer easy.

#pragma once

#include <stdint.h>

#include "esp_err.h"

// Called for a key that is not text, Enter or Backspace (for example the Chat
// key). `code` is one of the M9_KEY_* values of m9_keyboard.h.
typedef void (*m9_console_key_handler_t)(uint8_t code);

// Sets the function that receives the keys the console does not use itself.
void m9_console_set_key_handler(m9_console_key_handler_t handler);

// Lets output run on without "[more]" prompts and without updating the
// display, until input is asked for the next time. For replaying earlier
// text, where only the last screenful matters.
void m9_console_fast_forward_until_input(void);

// Makes the standard input and output of the calling task use the console.
// The text screen and the keyboard must have been started before.
esp_err_t m9_console_attach_to_this_task(void);

// SPDX-License-Identifier: GPL-3.0-or-later
//
// A scrolling text screen of 40 columns by 15 rows on the M9 display.
//
// Text is collected in memory first. Nothing changes on the display until
// m9_textscreen_flush() is called.

#pragma once

#include "esp_err.h"

#define M9_TEXTSCREEN_COLUMNS   40
#define M9_TEXTSCREEN_ROWS      15

// Prepares an empty screen. The display must be initialised first.
esp_err_t m9_textscreen_init(void);

// Adds one character at the cursor.
//   '\n'  moves to the start of the next line, scrolling when needed
//   '\b'  removes the character before the cursor, on the current line only
// Other characters outside printable ASCII are shown as '?'.
void m9_textscreen_put_char(char character);

// Adds a zero-terminated string, character by character.
void m9_textscreen_write(const char *text);

// Column of the cursor on its line: 0 at the start of a line.
int m9_textscreen_column(void);

// Sends every changed row to the display.
esp_err_t m9_textscreen_flush(void);

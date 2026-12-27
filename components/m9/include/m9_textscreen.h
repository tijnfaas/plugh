// SPDX-License-Identifier: GPL-3.0-or-later
//
// A text screen of 40 columns by 15 rows on the M9 display.
//
// The screen is a grid of character cells. It can be used in two ways:
//   - as a scrolling terminal: text is added at the cursor
//   - as a grid: any cell is set directly
//
// Changes are collected in memory. Nothing changes on the display until
// m9_textscreen_flush() is called.

#pragma once

#include <stdint.h>

#include "esp_err.h"

#define M9_TEXTSCREEN_COLUMNS   40
#define M9_TEXTSCREEN_ROWS      15

// Looks of a cell; combine with |.
#define M9_TEXT_NORMAL          0x00
#define M9_TEXT_REVERSE         0x01   // dark text on a light background
#define M9_TEXT_BOLD            0x02   // brighter text
#define M9_TEXT_UNDERLINE       0x04

// Prepares an empty screen. The display must be initialised first.
esp_err_t m9_textscreen_init(void);

// --- Scrolling terminal ------------------------------------------------------

// Adds one character at the cursor.
//   '\n'  moves to the start of the next line, scrolling when needed
//   '\b'  removes the character before the cursor, on the current line only
// Other characters outside printable ASCII are shown as '?'.
void m9_textscreen_put_char(char character);

// Adds a zero-terminated string, character by character.
void m9_textscreen_write(const char *text);

// Column of the cursor on its line: 0 at the start of a line.
int m9_textscreen_column(void);

// --- Grid ------------------------------------------------------------------

// Sets one cell. Positions outside the screen are ignored.
void m9_textscreen_set_cell(int row, int column, char character, uint8_t looks);

// Moves the cursor. The cursor is drawn as an inverted cell. Positions
// outside the screen are moved to the nearest cell.
void m9_textscreen_set_cursor(int row, int column);

// Empties the whole screen and moves the cursor to the top left.
void m9_textscreen_clear(void);

// Makes the next flush send every row again, changed or not.
void m9_textscreen_redraw_all(void);

// --- Display ---------------------------------------------------------------

// Sends every changed row to the display.
esp_err_t m9_textscreen_flush(void);

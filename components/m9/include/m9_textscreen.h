// SPDX-License-Identifier: GPL-3.0-or-later
//
// A text screen on the M9 display.
//
// The screen is a grid of character cells. It can be used in two ways:
//   - as a scrolling terminal: text is added at the cursor
//   - as a grid: any cell is set directly
//
// The size of the text decides how many cells there are:
//
//   large    40 columns by 15 rows
//   medium   45 columns by 17 rows
//   small    53 columns by 20 rows
//
// Changes are collected in memory. Nothing changes on the display until
// m9_textscreen_flush() is called.

#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

typedef enum {
    M9_TEXT_SIZE_LARGE,
    M9_TEXT_SIZE_MEDIUM,
    M9_TEXT_SIZE_SMALL,
} m9_text_size_t;

#define M9_TEXT_SIZE_COUNT          3

// The most columns and rows any size has.
#define M9_TEXTSCREEN_MAX_COLUMNS   53
#define M9_TEXTSCREEN_MAX_ROWS      20

// The colour themes. Each gives the screen its own background and colours
// for the kinds of text below.
typedef enum {
    M9_THEME_LANTERN,       // dark, amber headings, light blue input
    M9_THEME_AMBER,         // an amber terminal
    M9_THEME_PHOSPHOR,      // a green terminal
    M9_THEME_PAPER,         // dark text on cream
} m9_theme_t;

#define M9_THEME_COUNT              4
#define M9_THEME_DEFAULT            M9_THEME_PHOSPHOR

// Looks of a cell; combine with |. The theme decides the colours.
#define M9_TEXT_NORMAL          0x00
#define M9_TEXT_REVERSE         0x01   // a bar: the status line, a selection
#define M9_TEXT_BOLD            0x02   // a heading, such as the name of a room
#define M9_TEXT_UNDERLINE       0x04
#define M9_TEXT_INPUT           0x08   // what the player typed
#define M9_TEXT_DIM             0x10   // text of less importance

// Prepares an empty screen with large text. The display must be
// initialised first.
esp_err_t m9_textscreen_init(void);

// Changes the size of the text. This empties the screen. An unknown size
// counts as large.
esp_err_t m9_textscreen_set_size(m9_text_size_t size);

// Changes the colours. What is on the screen stays and is redrawn in the
// new colours. An unknown theme counts as the default one.
esp_err_t m9_textscreen_set_theme(m9_theme_t theme);

// The number of columns and rows at the current size of the text.
int m9_textscreen_columns(void);
int m9_textscreen_rows(void);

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

// Moves the cursor. The cursor is drawn as a block in the colour of the
// player's input. Positions
// outside the screen are moved to the nearest cell.
void m9_textscreen_set_cursor(int row, int column);

// Shows or hides the cursor. It is shown after m9_textscreen_set_size().
void m9_textscreen_show_cursor(bool visible);

// Empties the whole screen and moves the cursor to the top left.
void m9_textscreen_clear(void);

// Makes the next flush send every row again, changed or not.
void m9_textscreen_redraw_all(void);

// --- Display ---------------------------------------------------------------

// Sends every changed row to the display.
esp_err_t m9_textscreen_flush(void);

// SPDX-License-Identifier: GPL-3.0-or-later
//
// Drawing that the screens of PLUGH have in common: the library, the
// settings and the Wi-Fi screen. They draw through curses (see curses.h).

#pragma once

// Value getch() returns for the Enter key.
#define UI_KEY_ENTER        0x0D

// The row of the title bar.
#define UI_TITLE_ROW        0

// Writes `text` from column `column` of `row`, in the current looks, cut
// off at the right edge of the screen.
void ui_put_text(int row, int column, const char *text);

// Fills a whole row with spaces in the current looks.
void ui_fill_row(int row);

// Draws the bar at the top of the screen: `title` on the left and `detail`
// on the right. Pass "" for no detail.
void ui_draw_title(const char *title, const char *detail);

// Draws the line at the bottom of the screen that tells which keys do what.
void ui_draw_hint(const char *text);

// Empties the screen and draws the title bar and the hint.
void ui_draw_frame(const char *title, const char *detail, const char *hint);

// How the player left a screen.
typedef enum {
    UI_LEFT_BACK,       // one step back, with the Back key
    UI_LEFT_HOME,       // all the way to the library, with the Home key
} ui_left_t;

// Shows one or two lines of text under the title `title` and waits until
// the player presses Enter, Back or Home. Pass "" for no second line.
ui_left_t ui_show_message(const char *title, const char *first_line, const char *second_line);


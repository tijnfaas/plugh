// SPDX-License-Identifier: GPL-3.0-or-later
//
// Drawing that the screens of PLUGH have in common. See ui.h.

#include "ui.h"

#include <stdbool.h>
#include <string.h>

#include "curses.h"

void ui_put_text(int row, int column, const char *text)
{
    move(row, column);
    for (int i = 0; text[i] != '\0' && column + i < COLS; i++) {
        addch((unsigned char)text[i]);
    }
}

void ui_fill_row(int row)
{
    move(row, 0);
    clrtoeol();
}

void ui_draw_title(const char *title, const char *detail)
{
    attrset(A_REVERSE);
    ui_fill_row(UI_TITLE_ROW);
    ui_put_text(UI_TITLE_ROW, 1, title);
    // One empty column between the detail and the edge of the screen.
    int detail_column = COLS - (int)strlen(detail) - 1;
    if (detail_column > 0) {
        ui_put_text(UI_TITLE_ROW, detail_column, detail);
    }
    attrset(A_NORMAL);
}

void ui_draw_hint(const char *text)
{
    attrset(A_DIM);
    ui_fill_row(LINES - 1);
    ui_put_text(LINES - 1, 1, text);
    attrset(A_NORMAL);
}

void ui_draw_frame(const char *title, const char *detail, const char *hint)
{
    clear();
    ui_draw_title(title, detail);
    ui_draw_hint(hint);
}

// The row of the first line of a message.
#define MESSAGE_ROW     2

ui_left_t ui_show_message(const char *title, const char *first_line, const char *second_line)
{
    ui_draw_frame(title, "", "Back: return");
    ui_put_text(MESSAGE_ROW, 1, first_line);
    ui_put_text(MESSAGE_ROW + 1, 1, second_line);

    curs_set(0);
    timeout(-1);
    while (true) {
        int key = getch();
        if (key == KEY_M9_HOME) {
            return UI_LEFT_HOME;
        }
        if (key == UI_KEY_ENTER || key == KEY_M9_BACK) {
            return UI_LEFT_BACK;
        }
    }
}


// SPDX-License-Identifier: GPL-3.0-or-later
//
// The menu of a story. See story_menu.h.
//
// The menu is drawn over the screen of the story, from inside the story's own
// wait for a key: the Menu key arrives while GlkTerm is in getch(). That is
// why the menu does not set how long getch() waits, and why its caller must
// have the story draw its screen again afterwards.

#include "story_menu.h"

#include <stdbool.h>
#include <stdio.h>

#include "curses.h"
#include "m9_input.h"
#include "ui.h"

// Layout of the screen, in text rows and columns.
#define FIRST_LINE_ROW      2
#define NAME_COLUMN         1
#define VALUE_COLUMN        14

// The lines of the menu, in the order they are shown.
typedef enum {
    LINE_TEXT_SIZE,
    LINE_LIBRARY,
} menu_line_t;

#define LINE_COUNT          2

// The names of the sizes as the menu shows them, in the order of
// m9_text_size_t.
static const char *const TEXT_SIZE_NAMES[M9_TEXT_SIZE_COUNT] = {
    [M9_TEXT_SIZE_LARGE]  = "Large",
    [M9_TEXT_SIZE_MEDIUM] = "Medium",
    [M9_TEXT_SIZE_SMALL]  = "Small",
};

// Draws one line of the menu: its name and, when it has one, its value.
static void draw_line(menu_line_t line, const char *name, const char *value, bool selected)
{
    int row = FIRST_LINE_ROW + (int)line;
    attrset(selected ? A_REVERSE : A_NORMAL);
    ui_fill_row(row);
    ui_put_text(row, NAME_COLUMN, name);
    ui_put_text(row, VALUE_COLUMN, value);
    attrset(A_NORMAL);
}

// Draws the whole menu. The hint at the bottom depends on the selected line.
static void draw_menu(const char *title, m9_text_size_t text_size, menu_line_t selected)
{
    char size_text[16];
    snprintf(size_text, sizeof(size_text), "< %s >", TEXT_SIZE_NAMES[text_size]);

    const char *hint = (selected == LINE_TEXT_SIZE)
        ? "Left/Right: change   Back: story"
        : "Enter: leave the story   Back: story";
    ui_draw_frame(title, "", hint);

    draw_line(LINE_TEXT_SIZE, "Text size", size_text, selected == LINE_TEXT_SIZE);
    draw_line(LINE_LIBRARY, "To the library", "", selected == LINE_LIBRARY);
}

// Makes the text one size larger (`step` +1) or smaller (`step` -1), when
// there is such a size.
static void change_text_size(m9_text_size_t *text_size, int step)
{
    // The sizes of m9_text_size_t run from large to small.
    int size = (int)*text_size - step;
    if (size < 0 || size >= M9_TEXT_SIZE_COUNT) {
        return;
    }
    *text_size = (m9_text_size_t)size;
    m9_textscreen_set_size(*text_size);
    // Makes the new numbers of rows and columns known, and shows no cursor
    // again: changing the size shows it.
    initscr();
    curs_set(0);
}

story_menu_choice_t story_menu_show(const char *title, m9_text_size_t *text_size)
{
    menu_line_t selected = LINE_TEXT_SIZE;
    story_menu_choice_t choice;

    curs_set(0);
    m9_input_report_screen_keys(true);

    // The story decides how long getch() waits; a wait that ends without a
    // key just leads to another one.
    while (true) {
        draw_menu(title, *text_size, selected);
        int key = getch();

        if (key == KEY_M9_BACK || key == KEY_M9_MENU) {
            choice = STORY_MENU_RESUME;
            break;
        } else if (key == KEY_M9_HOME) {
            choice = STORY_MENU_LEAVE;
            break;
        } else if (key == UI_KEY_ENTER && selected == LINE_LIBRARY) {
            choice = STORY_MENU_LEAVE;
            break;
        } else if (key == KEY_UP || key == KEY_DOWN) {
            // With two lines, up and down both go to the other one.
            selected = (selected == LINE_TEXT_SIZE) ? LINE_LIBRARY : LINE_TEXT_SIZE;
        } else if ((key == KEY_LEFT || key == KEY_RIGHT) && selected == LINE_TEXT_SIZE) {
            change_text_size(text_size, key == KEY_RIGHT ? +1 : -1);
        }
    }

    m9_input_report_screen_keys(false);
    curs_set(1);
    return choice;
}

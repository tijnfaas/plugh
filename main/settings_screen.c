// SPDX-License-Identifier: GPL-3.0-or-later

#include "settings_screen.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "curses.h"
#include "m9_input.h"
#include "m9_textscreen.h"
#include "settings.h"

// Layout of the screen, in text rows and columns.
#define TITLE_ROW           0
#define FIRST_SETTING_ROW   2
#define NAME_COLUMN         1
#define VALUE_COLUMN        14

// Value getch() returns for the Enter key.
#define KEY_RETURN          0x0D

// The settings, in the order they are shown.
typedef enum {
    SETTING_TEXT_SIZE,
    SETTING_COLOURS,
} setting_t;

#define SETTING_COUNT       2

// The names of the values as the screen shows them, in the order of
// m9_text_size_t and m9_theme_t.
static const char *const TEXT_SIZE_NAMES[M9_TEXT_SIZE_COUNT] = {
    [M9_TEXT_SIZE_LARGE]  = "Large",
    [M9_TEXT_SIZE_MEDIUM] = "Medium",
    [M9_TEXT_SIZE_SMALL]  = "Small",
};

static const char *const THEME_NAMES[M9_THEME_COUNT] = {
    [M9_THEME_LANTERN]  = "Lantern",
    [M9_THEME_AMBER]    = "Amber",
    [M9_THEME_PHOSPHOR] = "Phosphor",
    [M9_THEME_PAPER]    = "Paper",
};

// Writes `text` from column `column`, cut off at the right edge of the screen.
static void put_text(int row, int column, const char *text)
{
    move(row, column);
    for (int i = 0; text[i] != '\0' && column + i < COLS; i++) {
        addch((unsigned char)text[i]);
    }
}

// Fills a whole row with spaces in the current looks.
static void fill_row(int row)
{
    move(row, 0);
    clrtoeol();
}

static void draw_setting(setting_t setting, const char *name, const char *value, bool selected)
{
    char value_text[32];
    snprintf(value_text, sizeof(value_text), "< %s >", value);

    int row = FIRST_SETTING_ROW + (int)setting;
    attrset(selected ? A_REVERSE : A_NORMAL);
    fill_row(row);
    put_text(row, NAME_COLUMN, name);
    put_text(row, VALUE_COLUMN, value_text);
    attrset(A_NORMAL);
}

static void draw_screen(setting_t selected)
{
    clear();

    attrset(A_REVERSE);
    fill_row(TITLE_ROW);
    put_text(TITLE_ROW, 1, "Settings");
    attrset(A_NORMAL);

    draw_setting(SETTING_TEXT_SIZE, "Text size", TEXT_SIZE_NAMES[settings_text_size()],
                 selected == SETTING_TEXT_SIZE);
    draw_setting(SETTING_COLOURS, "Colours", THEME_NAMES[settings_theme()],
                 selected == SETTING_COLOURS);

    attrset(A_DIM);
    put_text(LINES - 1, 1, "Left/Right: change   Enter: back");
    attrset(A_NORMAL);
}

// Makes the text one size larger (`step` +1) or smaller (`step` -1), when
// there is such a size.
static void change_text_size(int step)
{
    // The sizes of m9_text_size_t run from large to small.
    int size = (int)settings_text_size() - step;
    if (size < 0 || size >= M9_TEXT_SIZE_COUNT) {
        return;
    }
    settings_set_text_size((m9_text_size_t)size);
    m9_textscreen_set_size((m9_text_size_t)size);
    // Makes the new numbers of rows and columns known, and shows no cursor
    // again: changing the size shows it.
    initscr();
    curs_set(0);
}

// Changes to the next (`step` +1) or previous (`step` -1) colour theme,
// round the list.
static void change_theme(int step)
{
    int theme = ((int)settings_theme() + step + M9_THEME_COUNT) % M9_THEME_COUNT;
    settings_set_theme((m9_theme_t)theme);
    m9_textscreen_set_theme((m9_theme_t)theme);
}

void settings_screen_show(void)
{
    setting_t selected = SETTING_TEXT_SIZE;

    curs_set(0);
    timeout(-1);
    m9_input_report_map_key(true);

    while (true) {
        draw_screen(selected);
        int key = getch();

        if (key == KEY_RETURN || key == KEY_M9_MAP) {
            break;
        } else if (key == KEY_UP || key == KEY_DOWN) {
            // With two settings, up and down both go to the other one.
            int step = (key == KEY_DOWN) ? 1 : SETTING_COUNT - 1;
            selected = (setting_t)(((int)selected + step) % SETTING_COUNT);
        } else if (key == KEY_LEFT || key == KEY_RIGHT) {
            int step = (key == KEY_RIGHT) ? +1 : -1;
            if (selected == SETTING_TEXT_SIZE) {
                change_text_size(step);
            } else {
                change_theme(step);
            }
        }
    }
}

// SPDX-License-Identifier: GPL-3.0-or-later
//
// The settings screen. See settings_screen.h.

#include "settings_screen.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "curses.h"
#include "m9_input.h"
#include "m9_textscreen.h"
#include "settings.h"
#include "transfer_screen.h"
#include "ui.h"
#include "wifi.h"
#include "wifi_screen.h"

// Layout of the screen, in text rows and columns.
#define FIRST_SETTING_ROW   2
#define NAME_COLUMN         1
#define VALUE_COLUMN        14

// The settings, in the order they are shown.
typedef enum {
    SETTING_TEXT_SIZE,
    SETTING_COLOURS,
    SETTING_WIFI,
    SETTING_TRANSFER,
} setting_t;

#define SETTING_COUNT       4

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

// Draws one setting: its name and its value. A value that is chosen with
// Left and Right stands between arrows.
static void draw_setting(setting_t setting, const char *name, const char *value,
                         bool has_choices, bool selected)
{
    char value_text[40];
    snprintf(value_text, sizeof(value_text), has_choices ? "< %s >" : "%s", value);

    int row = FIRST_SETTING_ROW + (int)setting;
    attrset(selected ? A_REVERSE : A_NORMAL);
    ui_fill_row(row);
    ui_put_text(row, NAME_COLUMN, name);
    ui_put_text(row, VALUE_COLUMN, value_text);
    attrset(A_NORMAL);
}

// Draws the whole screen. The hint at the bottom depends on the selected
// setting: some are changed with Left and Right, others open a screen.
static void draw_screen(setting_t selected)
{
    const char *hint = "Left/Right: change   Back: return";
    if (selected == SETTING_WIFI) {
        hint = "Enter: networks   Back: return";
    } else if (selected == SETTING_TRANSFER) {
        hint = "Enter: open   Back: return";
    }
    ui_draw_frame("Settings", "", hint);

    draw_setting(SETTING_TEXT_SIZE, "Text size", TEXT_SIZE_NAMES[settings_text_size()],
                 true, selected == SETTING_TEXT_SIZE);
    draw_setting(SETTING_COLOURS, "Colours", THEME_NAMES[settings_theme()],
                 true, selected == SETTING_COLOURS);
    draw_setting(SETTING_WIFI, "Wi-Fi", wifi_is_connected() ? wifi_connected_ssid() : "Off",
                 false, selected == SETTING_WIFI);
    draw_setting(SETTING_TRANSFER, "Transfer", "Add and manage stories",
                 false, selected == SETTING_TRANSFER);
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
    m9_input_report_screen_keys(true);

    while (true) {
        draw_screen(selected);
        int key = getch();

        if (key == KEY_M9_BACK || key == KEY_M9_HOME || key == KEY_M9_MENU) {
            // The library is one step back, and it is home. The key that
            // opened this screen closes it too.
            return;
        } else if (key == UI_KEY_ENTER) {
            ui_left_t left = UI_LEFT_BACK;
            if (selected == SETTING_WIFI) {
                left = wifi_screen_show();
            } else if (selected == SETTING_TRANSFER) {
                left = transfer_screen_show();
            }
            if (left == UI_LEFT_HOME) {
                return;
            }
        } else if (key == KEY_UP || key == KEY_DOWN) {
            int step = (key == KEY_DOWN) ? 1 : SETTING_COUNT - 1;
            selected = (setting_t)(((int)selected + step) % SETTING_COUNT);
        } else if (key == KEY_LEFT || key == KEY_RIGHT) {
            int step = (key == KEY_RIGHT) ? +1 : -1;
            if (selected == SETTING_TEXT_SIZE) {
                change_text_size(step);
            } else if (selected == SETTING_COLOURS) {
                change_theme(step);
            }
        }
    }
}

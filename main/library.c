// SPDX-License-Identifier: GPL-3.0-or-later

#include "library.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "curses.h"
#include "m9_input.h"
#include "settings_screen.h"
#include "stories.h"
#include "ui.h"

// Layout of the screen, in text rows.
#define FIRST_LIST_ROW      2
#define ROWS_BELOW_LIST     2       // an empty row and the row with the keys

#define IN_PROGRESS_LABEL   "continue"

static int list_rows(void)
{
    return LINES - FIRST_LIST_ROW - ROWS_BELOW_LIST;
}

// The title bar: the name of the firmware and the number of stories.
static void draw_title(size_t story_count)
{
    char count_text[24];
    snprintf(count_text, sizeof(count_text), "%u %s", (unsigned)story_count,
             story_count == 1 ? "story" : "stories");
    ui_draw_title("PLUGH", count_text);
}

// The name the library shows for a story: its file name without the suffix.
static void display_name(const story_t *story, char *name, size_t name_bytes)
{
    snprintf(name, name_bytes, "%s", story->file_name);
    char *dot = strrchr(name, '.');
    if (dot != NULL && dot != name) {
        *dot = '\0';
    }
}

static void draw_story(int row, const story_t *story, bool selected)
{
    char name[STORY_NAME_BYTES];
    display_name(story, name, sizeof(name));

    // Keep the name clear of the label on the right.
    int label_column = COLS - (int)strlen(IN_PROGRESS_LABEL) - 1;
    int name_room = label_column - 2;
    if ((int)strlen(name) > name_room) {
        name[name_room] = '\0';
    }

    attrset(selected ? A_REVERSE : A_NORMAL);
    ui_fill_row(row);
    ui_put_text(row, 1, name);
    if (story->in_progress) {
        attrset(selected ? A_REVERSE : A_DIM);
        ui_put_text(row, label_column, IN_PROGRESS_LABEL);
    }
    attrset(A_NORMAL);
}

static void draw_list(const story_t *stories, size_t count, size_t first_shown, size_t selected)
{
    for (int row = 0; row < list_rows(); row++) {
        size_t index = first_shown + (size_t)row;
        if (index < count) {
            draw_story(FIRST_LIST_ROW + row, &stories[index], index == selected);
        } else {
            ui_fill_row(FIRST_LIST_ROW + row);
        }
    }
}

// The index of the next story after `selected` whose name starts with
// `letter`, searching round the list. Returns `selected` when there is none.
static size_t next_with_letter(const story_t *stories, size_t count, size_t selected, int letter)
{
    for (size_t step = 1; step <= count; step++) {
        size_t index = (selected + step) % count;
        if (tolower((unsigned char)stories[index].file_name[0]) == tolower(letter)) {
            return index;
        }
    }
    return selected;
}

static void show_no_stories(void)
{
    clear();
    draw_title(0);
    ui_put_text(2, 1, "There are no stories on the SD card.");
    ui_put_text(4, 1, "Story files belong in the folder");
    ui_put_text(5, 1, "plugh/games on the card.");
    ui_draw_hint("Chat: MeshCore");
    curs_set(0);
    refresh();
}

// Draws the parts of the screen that stay the same while choosing.
static void draw_frame(size_t story_count)
{
    clear();
    draw_title(story_count);
    ui_draw_hint("Enter: play  Map: menu  Chat: MeshCore");
}

bool library_choose(char *file_name)
{
    size_t count;
    story_t *stories = stories_list(&count);
    if (stories == NULL) {
        show_no_stories();
        return false;
    }

    size_t selected = 0;
    size_t first_shown = 0;

    // The selected row shows where the player is; no cursor is needed.
    curs_set(0);
    draw_frame(count);
    timeout(-1);
    m9_input_report_map_key(true);

    while (true) {
        // Scroll the list so that the selected story is on the screen.
        if (selected < first_shown) {
            first_shown = selected;
        }
        if (selected >= first_shown + (size_t)list_rows()) {
            first_shown = selected - (size_t)list_rows() + 1;
        }
        draw_list(stories, count, first_shown, selected);

        int key = getch();

        if (key == UI_KEY_ENTER) {
            break;
        } else if (key == KEY_UP) {
            selected = (selected == 0) ? count - 1 : selected - 1;
        } else if (key == KEY_DOWN) {
            selected = (selected + 1) % count;
        } else if (key == KEY_M9_MAP) {
            settings_screen_show();
            draw_frame(count);
        } else if (key > 0 && key < 0x80 && isalnum(key)) {
            selected = next_with_letter(stories, count, selected, key);
        }
    }

    m9_input_report_map_key(false);
    curs_set(1);
    strcpy(file_name, stories[selected].file_name);
    free(stories);
    return true;
}

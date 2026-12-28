// SPDX-License-Identifier: GPL-3.0-or-later
//
// The settings on the SD card. See settings.h.
//
// A settings file is read anew for every question and written whole for
// every change. The files are a few lines long and settings change rarely;
// keeping nothing in memory means there is nothing that can disagree with
// the card.

#include "settings.h"

#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "m9_sdcard.h"

#define SETTINGS_FILE       M9_SDCARD_MOUNT_POINT "/plugh/settings.txt"
#define TEXT_SIZE_NAME      "text-size"
#define THEME_NAME          "theme"

// Longest line of the settings file that is read; longer ones are ignored.
#define LINE_BYTES          64

// The values of the settings as they are written in the file, in the order
// of m9_text_size_t and m9_theme_t.
static const char *const TEXT_SIZE_VALUES[M9_TEXT_SIZE_COUNT] = {
    [M9_TEXT_SIZE_LARGE]  = "large",
    [M9_TEXT_SIZE_MEDIUM] = "medium",
    [M9_TEXT_SIZE_SMALL]  = "small",
};

static const char *const THEME_VALUES[M9_THEME_COUNT] = {
    [M9_THEME_LANTERN]  = "lantern",
    [M9_THEME_AMBER]    = "amber",
    [M9_THEME_PHOSPHOR] = "phosphor",
    [M9_THEME_PAPER]    = "paper",
};

// Looks up the setting `name` in the file at `path`. Fills `value`, a
// buffer of LINE_BYTES, and returns true when the file has a line for it.
static bool read_setting(const char *path, const char *name, char *value)
{
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        return false;
    }

    bool found = false;
    char line[LINE_BYTES];
    size_t name_length = strlen(name);
    while (!found && fgets(line, sizeof(line), file) != NULL) {
        line[strcspn(line, "\r\n")] = '\0';
        if (strncmp(line, name, name_length) == 0 && line[name_length] == '=') {
            strcpy(value, line + name_length + 1);
            found = true;
        }
    }
    fclose(file);
    return found;
}

// Reads the setting `name` from the file at `path` as one of `count`
// values. Returns the index of the value in `values`, or `fallback` when
// the file does not have one of them for this setting.
static int read_choice(const char *path, const char *name, const char *const *values, int count,
                       int fallback)
{
    char value[LINE_BYTES];
    if (!read_setting(path, name, value)) {
        return fallback;
    }
    for (int choice = 0; choice < count; choice++) {
        if (strcmp(value, values[choice]) == 0) {
            return choice;
        }
    }
    return fallback;
}

// Writes the settings file with these choices.
static void write_settings(m9_text_size_t size, m9_theme_t theme)
{
    FILE *file = fopen(SETTINGS_FILE, "w");
    if (file == NULL) {
        printf("Could not write %s: %s\n", SETTINGS_FILE, strerror(errno));
        return;
    }
    fprintf(file, "%s=%s\n", TEXT_SIZE_NAME, TEXT_SIZE_VALUES[size]);
    fprintf(file, "%s=%s\n", THEME_NAME, THEME_VALUES[theme]);
    fclose(file);
}

m9_text_size_t settings_text_size(void)
{
    return (m9_text_size_t)read_choice(SETTINGS_FILE, TEXT_SIZE_NAME, TEXT_SIZE_VALUES,
                                       M9_TEXT_SIZE_COUNT, M9_TEXT_SIZE_LARGE);
}

m9_theme_t settings_theme(void)
{
    return (m9_theme_t)read_choice(SETTINGS_FILE, THEME_NAME, THEME_VALUES, M9_THEME_COUNT,
                                   M9_THEME_DEFAULT);
}

void settings_set_text_size(m9_text_size_t size)
{
    if ((int)size < 0 || size >= M9_TEXT_SIZE_COUNT) {
        size = M9_TEXT_SIZE_LARGE;
    }
    write_settings(size, settings_theme());
}

void settings_set_theme(m9_theme_t theme)
{
    if ((int)theme < 0 || theme >= M9_THEME_COUNT) {
        theme = M9_THEME_DEFAULT;
    }
    write_settings(settings_text_size(), theme);
}

m9_text_size_t settings_story_text_size(const char *story_settings_path)
{
    return (m9_text_size_t)read_choice(story_settings_path, TEXT_SIZE_NAME, TEXT_SIZE_VALUES,
                                       M9_TEXT_SIZE_COUNT, settings_text_size());
}

void settings_set_story_text_size(const char *story_settings_path, m9_text_size_t size)
{
    if ((int)size < 0 || size >= M9_TEXT_SIZE_COUNT) {
        size = M9_TEXT_SIZE_LARGE;
    }

    // The size of the text is the only setting of a story, so the file is
    // written whole.
    FILE *file = fopen(story_settings_path, "w");
    if (file == NULL) {
        printf("Could not write %s: %s\n", story_settings_path, strerror(errno));
        return;
    }
    fprintf(file, "%s=%s\n", TEXT_SIZE_NAME, TEXT_SIZE_VALUES[size]);
    fclose(file);
}

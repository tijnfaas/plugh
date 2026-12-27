// SPDX-License-Identifier: GPL-3.0-or-later

#include "stories.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#include "builtin_stories.h"
#include "m9_sdcard.h"

#define PLUGH_FOLDER        M9_SDCARD_MOUNT_POINT "/plugh"
#define GAMES_FOLDER        PLUGH_FOLDER "/games"
#define SAVES_FOLDER        PLUGH_FOLDER "/saves"
#define LAST_STORY_FILE     PLUGH_FOLDER "/last-story.txt"
#define AUTOSAVE_NAME       "autosave"

// The kinds of story file the interpreter plays, by the end of the name.
static const char *const STORY_SUFFIXES[] = {
    ".z1", ".z2", ".z3", ".z4", ".z5", ".z6", ".z7", ".z8", ".zblorb", ".zlb",
};

// --- Helpers -----------------------------------------------------------------

static bool make_folder(const char *path)
{
    if (mkdir(path, 0775) == 0 || errno == EEXIST) {
        return true;
    }
    printf("Could not create %s: %s\n", path, strerror(errno));
    return false;
}

static bool is_regular_file(const char *path)
{
    struct stat info;
    return stat(path, &info) == 0 && S_ISREG(info.st_mode);
}

static bool ends_with(const char *text, const char *suffix)
{
    size_t text_length = strlen(text);
    size_t suffix_length = strlen(suffix);
    if (suffix_length > text_length) {
        return false;
    }
    return strcasecmp(text + text_length - suffix_length, suffix) == 0;
}

// True for a file name the library should list.
static bool is_story_name(const char *file_name)
{
    // Hidden files, among them the "._" companions macOS writes.
    if (file_name[0] == '.') {
        return false;
    }
    if (strlen(file_name) >= STORY_NAME_BYTES) {
        return false;
    }
    for (size_t i = 0; i < sizeof(STORY_SUFFIXES) / sizeof(STORY_SUFFIXES[0]); i++) {
        if (ends_with(file_name, STORY_SUFFIXES[i])) {
            return true;
        }
    }
    return false;
}

// --- Paths -------------------------------------------------------------------

void stories_story_path(const char *file_name, char *path)
{
    snprintf(path, STORY_PATH_BYTES, "%s/%s", GAMES_FOLDER, file_name);
}

void stories_autosave_path(const char *file_name, char *path)
{
    snprintf(path, STORY_PATH_BYTES, "%s/%s/%s", SAVES_FOLDER, file_name, AUTOSAVE_NAME);
}

bool stories_save_folder(const char *file_name, char *path)
{
    snprintf(path, STORY_PATH_BYTES, "%s/%s", SAVES_FOLDER, file_name);
    return make_folder(path);
}

bool stories_exists(const char *file_name)
{
    char path[STORY_PATH_BYTES];
    stories_story_path(file_name, path);
    return is_story_name(file_name) && is_regular_file(path);
}

// --- Built-in stories --------------------------------------------------------

// Copies one built-in story to the games folder, unless a file of that name
// and size is already there.
static bool install_builtin_story(const builtin_story_t *story)
{
    char path[STORY_PATH_BYTES];
    stories_story_path(story->file_name, path);
    size_t size = (size_t)(story->end - story->start);

    struct stat info;
    if (stat(path, &info) == 0 && (size_t)info.st_size == size) {
        return true;
    }

    FILE *file = fopen(path, "wb");
    if (file == NULL) {
        printf("Could not create %s: %s\n", path, strerror(errno));
        return false;
    }
    bool written = fwrite(story->start, 1, size, file) == size;
    written = (fclose(file) == 0) && written;
    if (!written) {
        printf("Could not write %s\n", path);
    }
    return written;
}

bool stories_prepare(void)
{
    if (!make_folder(PLUGH_FOLDER) || !make_folder(GAMES_FOLDER) || !make_folder(SAVES_FOLDER)) {
        return false;
    }

    bool all_installed = true;
    for (const builtin_story_t *story = BUILTIN_STORIES; story->file_name != NULL; story++) {
        all_installed = install_builtin_story(story) && all_installed;
    }
    return all_installed;
}

// --- Listing -----------------------------------------------------------------

static int compare_stories(const void *left, const void *right)
{
    const story_t *left_story = left;
    const story_t *right_story = right;
    return strcasecmp(left_story->file_name, right_story->file_name);
}

story_t *stories_list(size_t *count)
{
    *count = 0;

    DIR *folder = opendir(GAMES_FOLDER);
    if (folder == NULL) {
        printf("Could not read %s: %s\n", GAMES_FOLDER, strerror(errno));
        return NULL;
    }

    story_t *stories = malloc(STORIES_MAXIMUM * sizeof(story_t));
    if (stories == NULL) {
        closedir(folder);
        return NULL;
    }

    struct dirent *entry;
    while (*count < STORIES_MAXIMUM && (entry = readdir(folder)) != NULL) {
        if (!stories_exists(entry->d_name)) {
            continue;
        }
        story_t *story = &stories[*count];
        strcpy(story->file_name, entry->d_name);

        char autosave[STORY_PATH_BYTES];
        stories_autosave_path(story->file_name, autosave);
        story->in_progress = is_regular_file(autosave);
        (*count)++;
    }
    closedir(folder);

    if (*count == 0) {
        free(stories);
        return NULL;
    }
    qsort(stories, *count, sizeof(story_t), compare_stories);
    return stories;
}

// --- The story that is being played --------------------------------------------

bool stories_last_played(char *file_name)
{
    FILE *file = fopen(LAST_STORY_FILE, "r");
    if (file == NULL) {
        return false;
    }
    char *line = fgets(file_name, STORY_NAME_BYTES, file);
    fclose(file);
    if (line == NULL) {
        return false;
    }

    file_name[strcspn(file_name, "\r\n")] = '\0';
    return stories_exists(file_name);
}

bool stories_set_last_played(const char *file_name)
{
    FILE *file = fopen(LAST_STORY_FILE, "w");
    if (file == NULL) {
        printf("Could not write %s: %s\n", LAST_STORY_FILE, strerror(errno));
        return false;
    }
    bool written = fprintf(file, "%s\n", file_name) > 0;
    return (fclose(file) == 0) && written;
}

void stories_clear_last_played(void)
{
    // An empty file means the same as no file, and writing one works on
    // every file system.
    FILE *file = fopen(LAST_STORY_FILE, "w");
    if (file != NULL) {
        fclose(file);
    }
}

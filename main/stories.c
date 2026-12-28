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
#include <unistd.h>

#include "builtin_stories.h"
#include "m9_sdcard.h"

#define PLUGH_FOLDER        M9_SDCARD_MOUNT_POINT "/plugh"
#define GAMES_FOLDER        PLUGH_FOLDER "/games"
#define SAVES_FOLDER        PLUGH_FOLDER "/saves"
#define LAST_STORY_FILE     PLUGH_FOLDER "/last-story.txt"
#define UPLOAD_FILE         PLUGH_FOLDER "/upload.tmp"
#define AUTOSAVE_NAME       "autosave"
#define SETTINGS_NAME       "settings.txt"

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

// Characters that may not be in the name of a story file: the ones that
// FAT file systems do not allow, and the ones with a meaning in a path or
// in the text of a web page.
#define FORBIDDEN_CHARACTERS    "/\\:*?\"<>|&'"

bool stories_is_valid_name(const char *file_name)
{
    // Hidden files, among them the "._" companions macOS writes.
    if (file_name[0] == '.') {
        return false;
    }
    if (strlen(file_name) >= STORY_NAME_BYTES) {
        return false;
    }
    for (const char *character = file_name; *character != '\0'; character++) {
        unsigned char code = (unsigned char)*character;
        if (code < 0x20 || code > 0x7E || strchr(FORBIDDEN_CHARACTERS, code) != NULL) {
            return false;
        }
    }
    for (size_t i = 0; i < sizeof(STORY_SUFFIXES) / sizeof(STORY_SUFFIXES[0]); i++) {
        // The suffix alone is not a name.
        if (ends_with(file_name, STORY_SUFFIXES[i]) &&
            strlen(file_name) > strlen(STORY_SUFFIXES[i])) {
            return true;
        }
    }
    return false;
}

static bool is_folder(const char *path)
{
    struct stat info;
    return stat(path, &info) == 0 && S_ISDIR(info.st_mode);
}

static void save_folder_path(const char *file_name, char *path)
{
    snprintf(path, STORY_PATH_BYTES, "%s/%s", SAVES_FOLDER, file_name);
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

void stories_settings_path(const char *file_name, char *path)
{
    snprintf(path, STORY_PATH_BYTES, "%s/%s/%s", SAVES_FOLDER, file_name, SETTINGS_NAME);
}

bool stories_save_folder(const char *file_name, char *path)
{
    save_folder_path(file_name, path);
    return make_folder(path);
}

bool stories_exists(const char *file_name)
{
    char path[STORY_PATH_BYTES];
    stories_story_path(file_name, path);
    return stories_is_valid_name(file_name) && is_regular_file(path);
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
    bool first_time = !is_folder(GAMES_FOLDER);

    if (!make_folder(PLUGH_FOLDER) || !make_folder(GAMES_FOLDER) || !make_folder(SAVES_FOLDER)) {
        return false;
    }
    if (!first_time) {
        return true;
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

        char path[STORY_PATH_BYTES];
        struct stat info;
        stories_story_path(story->file_name, path);
        story->size_bytes = (stat(path, &info) == 0) ? (unsigned long)info.st_size : 0;

        stories_autosave_path(story->file_name, path);
        story->in_progress = is_regular_file(path);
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

// --- Changing the stories ------------------------------------------------------

// True when `file_name` is the story that is being played.
static bool is_last_played(const char *file_name)
{
    char last_played[STORY_NAME_BYTES];
    return stories_last_played(last_played) && strcmp(last_played, file_name) == 0;
}

// Deletes the files in a folder and then the folder itself. Folders inside
// it are not expected and make this fail. A folder that is not there counts
// as deleted.
static bool delete_folder(const char *folder_path)
{
    DIR *folder = opendir(folder_path);
    if (folder == NULL) {
        return errno == ENOENT;
    }

    bool emptied = true;
    struct dirent *entry;
    while ((entry = readdir(folder)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            continue;
        }
        char path[STORY_PATH_BYTES + sizeof(entry->d_name)];
        snprintf(path, sizeof(path), "%s/%s", folder_path, entry->d_name);
        emptied = (remove(path) == 0) && emptied;
    }
    closedir(folder);

    return emptied && rmdir(folder_path) == 0;
}

void stories_upload_path(char *path)
{
    snprintf(path, STORY_PATH_BYTES, "%s", UPLOAD_FILE);
}

void stories_discard_upload(void)
{
    remove(UPLOAD_FILE);
}

stories_result_t stories_accept_upload(const char *file_name)
{
    if (!stories_is_valid_name(file_name)) {
        stories_discard_upload();
        return STORIES_BAD_NAME;
    }

    char path[STORY_PATH_BYTES];
    stories_story_path(file_name, path);

    // Renaming does not replace a file, so the old story goes first.
    if (is_regular_file(path) && remove(path) != 0) {
        stories_discard_upload();
        return STORIES_FAILED;
    }
    if (rename(UPLOAD_FILE, path) != 0) {
        printf("Could not move the upload to %s: %s\n", path, strerror(errno));
        stories_discard_upload();
        return STORIES_FAILED;
    }
    return STORIES_OK;
}

stories_result_t stories_delete(const char *file_name)
{
    if (!stories_is_valid_name(file_name)) {
        return STORIES_BAD_NAME;
    }
    if (!stories_exists(file_name)) {
        return STORIES_NOT_FOUND;
    }

    if (is_last_played(file_name)) {
        stories_clear_last_played();
    }

    char path[STORY_PATH_BYTES];
    stories_story_path(file_name, path);
    if (remove(path) != 0) {
        printf("Could not delete %s: %s\n", path, strerror(errno));
        return STORIES_FAILED;
    }

    // The story is gone; saved files that stay behind are only clutter.
    save_folder_path(file_name, path);
    if (!delete_folder(path)) {
        printf("Could not delete everything in %s\n", path);
    }
    return STORIES_OK;
}

stories_result_t stories_rename(const char *file_name, const char *new_name)
{
    if (!stories_is_valid_name(file_name) || !stories_is_valid_name(new_name)) {
        return STORIES_BAD_NAME;
    }
    if (!stories_exists(file_name)) {
        return STORIES_NOT_FOUND;
    }
    // FAT file systems do not tell capitals from small letters, so a name
    // that only differs in those is the same file, not an existing other.
    bool same_file = strcasecmp(file_name, new_name) == 0;
    if (!same_file && stories_exists(new_name)) {
        return STORIES_EXISTS;
    }
    if (strcmp(file_name, new_name) == 0) {
        return STORIES_OK;
    }

    bool was_last_played = is_last_played(file_name);

    char old_path[STORY_PATH_BYTES];
    char new_path[STORY_PATH_BYTES];
    stories_story_path(file_name, old_path);
    stories_story_path(new_name, new_path);
    if (rename(old_path, new_path) != 0) {
        printf("Could not rename %s: %s\n", old_path, strerror(errno));
        return STORIES_FAILED;
    }

    // What was saved goes along. Saved files left over from an earlier
    // story of the new name would be in the way, and belong to no story.
    save_folder_path(file_name, old_path);
    save_folder_path(new_name, new_path);
    if (is_folder(old_path)) {
        if (!same_file) {
            delete_folder(new_path);
        }
        if (rename(old_path, new_path) != 0) {
            printf("Could not rename %s: %s\n", old_path, strerror(errno));
        }
    }

    if (was_last_played) {
        stories_set_last_played(new_name);
    }
    return STORIES_OK;
}

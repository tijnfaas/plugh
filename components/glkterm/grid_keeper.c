// SPDX-License-Identifier: GPL-3.0-or-later
//
// Keeps what a story has drawn in its grid window (the status line, a box,
// a menu) in a file, and puts it back when the story is resumed.
//
// An interpreter that resumes from its own autosave gets the story back,
// but not what was on the screen: the grid window stays empty until the
// story draws it again, which most stories only do after the next command.
// GlkTerm has all the text of the window, so it can keep it.
//
// This file is part of PLUGH, not of GlkTerm. See glkterm_run.h.

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <curses.h>

#include "glk.h"
#include "glkterm.h"
#include "gtw_grid.h"

#include "glkterm_run.h"

// The number of columns kept of every line: what a grid line holds at least
// (STORE_WIDTH in src/gtw_grid.c).
#define KEPT_COLUMNS        80

// The most lines that are kept; a grid window is never taller than the
// screen.
#define KEPT_ROWS_MAXIMUM   64

// Room for the path of the file, including the closing zero, and for the
// path of the file a new version is written to.
#define PATH_BYTES          200
#define NEW_SUFFIX          ".new"

// The file starts with these bytes. After them come, for every line, its
// characters and then the style of every character.
typedef struct {
    char magic[4];          // "PLGR"
    uint8_t version;        // FILE_VERSION
    uint8_t rows;
    uint8_t columns;        // KEPT_COLUMNS
    uint8_t unused;
    uint8_t checksum[4];    // of everything after the header, lowest byte first
} file_header_t;

#define FILE_MAGIC          "PLGR"
#define FILE_VERSION        1
#define BYTES_PER_ROW       (2 * KEPT_COLUMNS)

static bool s_active;
static bool s_restore_pending;
static char s_path[PATH_BYTES];
static char s_new_path[PATH_BYTES + sizeof(NEW_SUFFIX)];

// What was written last, to write only when something has changed.
static bool s_written;
static int s_written_rows;
static uint32_t s_written_checksum;

void glkterm_keep_grid(const char *path, int restore)
{
    s_active = false;
    if (path == NULL || strlen(path) >= PATH_BYTES) {
        return;
    }
    strcpy(s_path, path);
    snprintf(s_new_path, sizeof(s_new_path), "%s%s", path, NEW_SUFFIX);
    s_restore_pending = (restore != 0);
    s_written = false;
    s_active = true;
}

// The first grid window that has lines, or NULL. A story has one: the
// window of its status line.
static window_textgrid_t *find_grid(void)
{
    window_t *win;
    for (win = gli_window_iterate_treeorder(NULL); win != NULL;
         win = gli_window_iterate_treeorder(win)) {
        if (win->type == wintype_TextGrid) {
            window_textgrid_t *grid = win->data;
            if (grid->lines != NULL && grid->height > 0) {
                return grid;
            }
        }
    }
    return NULL;
}

// A checksum that also changes when bytes change places (FNV-1a).
static uint32_t checksum_of(const uint8_t *bytes, size_t count)
{
    uint32_t checksum = 2166136261u;
    for (size_t i = 0; i < count; i++) {
        checksum = (checksum ^ bytes[i]) * 16777619u;
    }
    return checksum;
}

// Copies the lines of the grid to `body`, which has room for `rows` lines.
static void copy_from_grid(const window_textgrid_t *grid, int rows, uint8_t *body)
{
    for (int row = 0; row < rows; row++) {
        const tgline_t *line = &grid->lines[row];
        uint8_t *chars = body + (size_t)row * BYTES_PER_ROW;
        uint8_t *styles = chars + KEPT_COLUMNS;
        for (int column = 0; column < KEPT_COLUMNS; column++) {
            bool held = column < line->size;
            chars[column] = held ? (uint8_t)line->chars[column] : ' ';
            styles[column] = held ? line->attrs[column] : style_Normal;
        }
    }
}

// Copies `rows` lines from `body` to the grid and marks them for drawing.
static void copy_to_grid(window_textgrid_t *grid, int rows, const uint8_t *body)
{
    if (rows > grid->height) {
        rows = grid->height;
    }
    for (int row = 0; row < rows; row++) {
        tgline_t *line = &grid->lines[row];
        const uint8_t *chars = body + (size_t)row * BYTES_PER_ROW;
        const uint8_t *styles = chars + KEPT_COLUMNS;
        for (int column = 0; column < KEPT_COLUMNS && column < line->size; column++) {
            line->chars[column] = (char)chars[column];
            line->attrs[column] = (styles[column] < style_NUMSTYLES) ? styles[column] : style_Normal;
        }
        line->dirtybeg = 0;
        line->dirtyend = grid->width;
    }
    grid->dirtybeg = 0;
    grid->dirtyend = grid->height;
}

// Writes the file. The new version gets a name of its own and takes the
// place of the old one when it is complete, so that a power failure leaves
// a whole file or an unfinished one that restore() recognises.
static void write_file(int rows, const uint8_t *body, uint32_t checksum)
{
    file_header_t header = { .version = FILE_VERSION, .rows = (uint8_t)rows,
                             .columns = KEPT_COLUMNS };
    memcpy(header.magic, FILE_MAGIC, sizeof(header.magic));
    for (int i = 0; i < 4; i++) {
        header.checksum[i] = (uint8_t)(checksum >> (8 * i));
    }

    FILE *file = fopen(s_new_path, "wb");
    if (file == NULL) {
        return;
    }
    size_t body_bytes = (size_t)rows * BYTES_PER_ROW;
    bool written = fwrite(&header, 1, sizeof(header), file) == sizeof(header) &&
                   fwrite(body, 1, body_bytes, file) == body_bytes;
    written = (fclose(file) == 0) && written;
    if (!written) {
        remove(s_new_path);
        return;
    }
    remove(s_path);
    rename(s_new_path, s_path);
}

// Brings the file up to date with the grid window, when the window has
// changed since the last time. A story without a grid window gets a file
// without lines.
static void save(void)
{
    window_textgrid_t *grid = find_grid();
    int rows = (grid != NULL) ? grid->height : 0;
    if (rows > KEPT_ROWS_MAXIMUM) {
        rows = KEPT_ROWS_MAXIMUM;
    }

    // One byte at least, so that there is a buffer when there are no lines.
    size_t body_bytes = (size_t)rows * BYTES_PER_ROW;
    uint8_t *body = malloc(body_bytes + 1);
    if (body == NULL) {
        return;
    }
    if (grid != NULL) {
        copy_from_grid(grid, rows, body);
    }

    uint32_t checksum = checksum_of(body, body_bytes);
    if (!s_written || rows != s_written_rows || checksum != s_written_checksum) {
        write_file(rows, body, checksum);
        s_written = true;
        s_written_rows = rows;
        s_written_checksum = checksum;
    }
    free(body);
}

// Puts back what the file holds. Does nothing when the file is missing,
// unfinished or damaged: the grid then stays as the interpreter left it.
static void restore(void)
{
    // What is left of a write that the power interrupted.
    remove(s_new_path);

    FILE *file = fopen(s_path, "rb");
    if (file == NULL) {
        return;
    }

    file_header_t header;
    uint8_t *body = NULL;
    bool valid = fread(&header, 1, sizeof(header), file) == sizeof(header) &&
                 memcmp(header.magic, FILE_MAGIC, sizeof(header.magic)) == 0 &&
                 header.version == FILE_VERSION && header.columns == KEPT_COLUMNS &&
                 header.rows <= KEPT_ROWS_MAXIMUM;
    size_t body_bytes = 0;
    if (valid) {
        body_bytes = (size_t)header.rows * BYTES_PER_ROW;
        body = malloc(body_bytes + 1);
        valid = body != NULL && fread(body, 1, body_bytes, file) == body_bytes;
    }
    fclose(file);

    if (valid) {
        uint32_t checksum = 0;
        for (int i = 0; i < 4; i++) {
            checksum |= (uint32_t)header.checksum[i] << (8 * i);
        }
        window_textgrid_t *grid = find_grid();
        if (checksum == checksum_of(body, body_bytes) && grid != NULL) {
            copy_to_grid(grid, header.rows, body);
        }
    }
    free(body);
}

void glkterm_grid_keeper_before_input(void)
{
    if (!s_active) {
        return;
    }
    if (s_restore_pending) {
        s_restore_pending = false;
        restore();
    }
    save();
}

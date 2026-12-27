// SPDX-License-Identifier: GPL-3.0-or-later

#include "m9_textscreen.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "m9_display.h"
#include "m9_font_8x16.h"

_Static_assert(M9_TEXTSCREEN_COLUMNS * M9_FONT_WIDTH == M9_DISPLAY_WIDTH,
               "the text columns must fill the display width exactly");
_Static_assert(M9_TEXTSCREEN_ROWS * M9_FONT_HEIGHT == M9_DISPLAY_HEIGHT,
               "the text rows must fill the display height exactly");

// White on black. Both bytes of each colour are equal, so the byte order of
// the display does not matter here.
#define COLOUR_TEXT         0xFF
#define COLOUR_BACKGROUND   0x00

static char s_cells[M9_TEXTSCREEN_ROWS][M9_TEXTSCREEN_COLUMNS];
static bool s_row_changed[M9_TEXTSCREEN_ROWS];
static int s_cursor_row;
static int s_cursor_column;
static uint8_t *s_row_pixels;

static void clear_row(int row)
{
    memset(s_cells[row], ' ', M9_TEXTSCREEN_COLUMNS);
    s_row_changed[row] = true;
}

static void scroll_up_one_row(void)
{
    memmove(s_cells[0], s_cells[1], sizeof(s_cells[0]) * (M9_TEXTSCREEN_ROWS - 1));
    for (int row = 0; row < M9_TEXTSCREEN_ROWS - 1; row++) {
        s_row_changed[row] = true;
    }
    clear_row(M9_TEXTSCREEN_ROWS - 1);
}

static void move_to_next_line(void)
{
    s_row_changed[s_cursor_row] = true;   // the cursor leaves this row
    s_cursor_column = 0;
    if (s_cursor_row < M9_TEXTSCREEN_ROWS - 1) {
        s_cursor_row++;
    } else {
        scroll_up_one_row();
    }
    s_row_changed[s_cursor_row] = true;
}

static void remove_previous_character(void)
{
    if (s_cursor_column == 0) {
        return;
    }
    s_cursor_column--;
    s_cells[s_cursor_row][s_cursor_column] = ' ';
    s_row_changed[s_cursor_row] = true;
}

static void add_printable_character(char character)
{
    s_cells[s_cursor_row][s_cursor_column] = character;
    s_row_changed[s_cursor_row] = true;
    s_cursor_column++;
    if (s_cursor_column == M9_TEXTSCREEN_COLUMNS) {
        move_to_next_line();
    }
}

static const uint8_t *glyph_for(char character)
{
    uint8_t code = (uint8_t)character;
    if (code < M9_FONT_FIRST_CHAR || code > M9_FONT_LAST_CHAR) {
        code = '?';
    }
    return m9_font_8x16[code - M9_FONT_FIRST_CHAR];
}

// Fills s_row_pixels with the picture of one text row.
static void render_row(int row)
{
    for (int column = 0; column < M9_TEXTSCREEN_COLUMNS; column++) {
        const uint8_t *glyph = glyph_for(s_cells[row][column]);
        // The cursor is shown as an inverted cell.
        bool inverted = (row == s_cursor_row && column == s_cursor_column);

        for (int y = 0; y < M9_FONT_HEIGHT; y++) {
            uint8_t bits = inverted ? (uint8_t)~glyph[y] : glyph[y];
            uint8_t *pixel = s_row_pixels +
                ((size_t)y * M9_DISPLAY_WIDTH + (size_t)column * M9_FONT_WIDTH) *
                M9_DISPLAY_BYTES_PER_PIXEL;

            for (int x = 0; x < M9_FONT_WIDTH; x++) {
                uint8_t colour = (bits & (0x80 >> x)) ? COLOUR_TEXT : COLOUR_BACKGROUND;
                pixel[0] = colour;
                pixel[1] = colour;
                pixel += M9_DISPLAY_BYTES_PER_PIXEL;
            }
        }
    }
}

esp_err_t m9_textscreen_init(void)
{
    if (s_row_pixels == NULL) {
        s_row_pixels = m9_display_alloc_pixels(M9_DISPLAY_WIDTH, M9_FONT_HEIGHT);
        if (s_row_pixels == NULL) {
            return ESP_ERR_NO_MEM;
        }
    }

    for (int row = 0; row < M9_TEXTSCREEN_ROWS; row++) {
        clear_row(row);
    }
    s_cursor_row = 0;
    s_cursor_column = 0;
    return m9_textscreen_flush();
}

void m9_textscreen_put_char(char character)
{
    if (character == '\n') {
        move_to_next_line();
    } else if (character == '\b') {
        remove_previous_character();
    } else {
        add_printable_character(character);
    }
}

void m9_textscreen_write(const char *text)
{
    for (const char *character = text; *character != '\0'; character++) {
        m9_textscreen_put_char(*character);
    }
}

int m9_textscreen_column(void)
{
    return s_cursor_column;
}

esp_err_t m9_textscreen_flush(void)
{
    if (s_row_pixels == NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    for (int row = 0; row < M9_TEXTSCREEN_ROWS; row++) {
        if (!s_row_changed[row]) {
            continue;
        }
        render_row(row);
        esp_err_t err = m9_display_draw(0, row * M9_FONT_HEIGHT,
                                        M9_DISPLAY_WIDTH, M9_FONT_HEIGHT, s_row_pixels);
        if (err != ESP_OK) {
            return err;
        }
        s_row_changed[row] = false;
    }
    return ESP_OK;
}

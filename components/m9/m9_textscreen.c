// SPDX-License-Identifier: GPL-3.0-or-later
//
// The text screen: a grid of character cells on the display.
//
// How it is built:
//
//   - s_cells holds, for every cell, a character and its looks. That is the
//     whole content of the screen; nothing is kept as pixels.
//   - Changing a cell only marks its row as changed. m9_textscreen_flush()
//     draws the changed rows, a whole row at a time: it renders the row into
//     one buffer of pixels and sends that to the display. A row is the unit
//     because that is the largest block the display driver sends in one go.
//   - A glyph is stored as one byte per pixel that says how much of the pixel
//     the letter covers. render_cell() mixes the colour of the text and of
//     the background with it, in SHADES steps, which gives smooth edges in
//     any pair of colours.
//   - The size of the text is the font; the font decides how many cells fit.
//     A theme is a set of colours; the looks of a cell decide which one.
//
// See include/m9_textscreen.h for how it is used.

#include "m9_textscreen.h"

#include <stdbool.h>
#include <string.h>

#include "m9_display.h"
#include "m9_font.h"

// A colour as red, green and blue in the ranges of the display's RGB565
// format: 5, 6 and 5 bits.
typedef struct {
    uint8_t red;        // 0..31
    uint8_t green;      // 0..63
    uint8_t blue;       // 0..31
} colour_t;

// Makes a colour from the usual 8 bits per part.
#define RGB(red, green, blue)   { (red) >> 3, (green) >> 2, (blue) >> 3 }

// The colours of a theme, by what they are used for.
typedef struct {
    colour_t background;
    colour_t text;
    colour_t heading;           // M9_TEXT_BOLD
    colour_t input;             // M9_TEXT_INPUT, and the cursor
    colour_t dim;               // M9_TEXT_DIM
    colour_t bar_background;    // M9_TEXT_REVERSE
    colour_t bar_text;
} theme_colours_t;

static const theme_colours_t THEMES[M9_THEME_COUNT] = {
    [M9_THEME_LANTERN] = {
        .background     = RGB(0x0A, 0x0E, 0x14),
        .text           = RGB(0xD6, 0xD2, 0xC4),
        .heading        = RGB(0xFF, 0xB0, 0x00),
        .input          = RGB(0x7F, 0xD0, 0xFF),
        .dim            = RGB(0x7A, 0x7F, 0x87),
        .bar_background = RGB(0xFF, 0xB0, 0x00),
        .bar_text       = RGB(0x0A, 0x0E, 0x14),
    },
    [M9_THEME_AMBER] = {
        .background     = RGB(0x00, 0x00, 0x00),
        .text           = RGB(0xFF, 0xA0, 0x00),
        .heading        = RGB(0xFF, 0xD0, 0x70),
        .input          = RGB(0xFF, 0xF0, 0xC0),
        .dim            = RGB(0xA0, 0x68, 0x00),
        .bar_background = RGB(0xFF, 0xA0, 0x00),
        .bar_text       = RGB(0x00, 0x00, 0x00),
    },
    [M9_THEME_PHOSPHOR] = {
        .background     = RGB(0x00, 0x10, 0x04),
        .text           = RGB(0x33, 0xE0, 0x66),
        .heading        = RGB(0xA0, 0xFF, 0xB8),
        .input          = RGB(0xE8, 0xFF, 0xE8),
        .dim            = RGB(0x1C, 0x80, 0x38),
        .bar_background = RGB(0x33, 0xE0, 0x66),
        .bar_text       = RGB(0x00, 0x10, 0x04),
    },
    [M9_THEME_PAPER] = {
        .background     = RGB(0xF0, 0xE8, 0xD4),
        .text           = RGB(0x2A, 0x26, 0x20),
        .heading        = RGB(0x8C, 0x1C, 0x1C),
        .input          = RGB(0x1C, 0x4C, 0x8C),
        .dim            = RGB(0x8A, 0x82, 0x72),
        .bar_background = RGB(0x2A, 0x26, 0x20),
        .bar_text       = RGB(0xF0, 0xE8, 0xD4),
    },
};

static const theme_colours_t *s_theme = &THEMES[M9_THEME_DEFAULT];

// The steps between background and text colour used for the edges of the
// letters. The coverage of a pixel (0..255) is reduced to this many steps.
#define SHADES              16
#define COVERAGE_PER_SHADE  (256 / SHADES)

// The tallest font; the pixel buffer holds one text row of this height.
#define TALLEST_FONT_PIXELS 16

typedef struct {
    char character;
    uint8_t looks;
} cell_t;

static cell_t s_cells[M9_TEXTSCREEN_MAX_ROWS][M9_TEXTSCREEN_MAX_COLUMNS];
static bool s_row_changed[M9_TEXTSCREEN_MAX_ROWS];
static int s_cursor_row;
static int s_cursor_column;
static bool s_cursor_visible = true;
static uint8_t *s_row_pixels;

// The font in use, and what follows from it: the size of the grid and the
// unused pixels left and above it (the grid is centred on the display).
static const m9_font_t *s_font = &M9_FONT_LARGE;
static int s_columns;
static int s_rows;
static int s_left_margin;
static int s_top_margin;

static const cell_t EMPTY_CELL = { ' ', M9_TEXT_NORMAL };

// Empties one row of cells and marks it for drawing.
static void clear_row(int row)
{
    for (int column = 0; column < s_columns; column++) {
        s_cells[row][column] = EMPTY_CELL;
    }
    s_row_changed[row] = true;
}

// Moves every row one up; the top row is lost and the bottom row becomes
// empty. All rows are marked for drawing, since all of them changed.
static void scroll_up_one_row(void)
{
    memmove(s_cells[0], s_cells[1], sizeof(s_cells[0]) * (size_t)(s_rows - 1));
    for (int row = 0; row < s_rows - 1; row++) {
        s_row_changed[row] = true;
    }
    clear_row(s_rows - 1);
}

// Moves the cursor to the start of the next row. On the last row the screen
// scrolls instead, so the cursor is always on a row that exists.
static void move_to_next_line(void)
{
    s_row_changed[s_cursor_row] = true;   // the cursor leaves this row
    s_cursor_column = 0;
    if (s_cursor_row < s_rows - 1) {
        s_cursor_row++;
    } else {
        scroll_up_one_row();
    }
    s_row_changed[s_cursor_row] = true;
}

// Backspace: empties the cell before the cursor and moves the cursor there.
// It does not go back to the previous row.
static void remove_previous_character(void)
{
    if (s_cursor_column == 0) {
        return;
    }
    s_cursor_column--;
    s_cells[s_cursor_row][s_cursor_column] = EMPTY_CELL;
    s_row_changed[s_cursor_row] = true;
}

// Puts a character at the cursor and moves the cursor on, to the next row
// when the row is full.
static void add_printable_character(char character)
{
    s_cells[s_cursor_row][s_cursor_column] = (cell_t){ character, M9_TEXT_NORMAL };
    s_row_changed[s_cursor_row] = true;
    s_cursor_column++;
    if (s_cursor_column == s_columns) {
        move_to_next_line();
    }
}

// The coverage bytes of the glyph for `character` in the current font.
static const uint8_t *glyph_for(char character)
{
    uint8_t code = (uint8_t)character;
    if (code < M9_FONT_FIRST_CHAR || code > M9_FONT_LAST_CHAR) {
        code = '?';
    }
    size_t glyph_bytes = (size_t)s_font->width * s_font->height;
    return s_font->coverage + (size_t)(code - M9_FONT_FIRST_CHAR) * glyph_bytes;
}

// One step of the way from `paper` to `ink`: shade 0 is paper, the last
// shade is ink.
static uint8_t mix(uint8_t paper, uint8_t ink, int shade)
{
    int last = SHADES - 1;
    return (uint8_t)((paper * (last - shade) + ink * shade + last / 2) / last);
}

// Stores a colour the way the display wants it: RGB565, high byte first.
static void store_pixel(uint8_t *pixel, colour_t colour)
{
    uint16_t rgb565 = (uint16_t)((colour.red << 11) | (colour.green << 5) | colour.blue);
    pixel[0] = (uint8_t)(rgb565 >> 8);
    pixel[1] = (uint8_t)(rgb565 & 0xFF);
}

// Draws one cell into s_row_pixels.
static void render_cell(int row, int column)
{
    cell_t cell = s_cells[row][column];
    const uint8_t *coverage = glyph_for(cell.character);

    // The kind of text decides the colour of the letters. When a cell has
    // several looks, the first of these that applies wins.
    colour_t paper = s_theme->background;
    colour_t ink = s_theme->text;
    bool is_cursor = s_cursor_visible && row == s_cursor_row && column == s_cursor_column;
    if (is_cursor) {
        paper = s_theme->input;
        ink = s_theme->background;
    } else if (cell.looks & M9_TEXT_REVERSE) {
        paper = s_theme->bar_background;
        ink = s_theme->bar_text;
    } else if (cell.looks & M9_TEXT_INPUT) {
        ink = s_theme->input;
    } else if (cell.looks & M9_TEXT_BOLD) {
        ink = s_theme->heading;
    } else if (cell.looks & M9_TEXT_DIM) {
        ink = s_theme->dim;
    }

    // The colours from paper to ink, as bytes for the display.
    uint8_t shades[SHADES][M9_DISPLAY_BYTES_PER_PIXEL];
    for (int shade = 0; shade < SHADES; shade++) {
        colour_t colour = {
            mix(paper.red, ink.red, shade),
            mix(paper.green, ink.green, shade),
            mix(paper.blue, ink.blue, shade),
        };
        store_pixel(shades[shade], colour);
    }

    int underline_y = s_font->height - 2;
    int left = s_left_margin + column * s_font->width;

    for (int y = 0; y < s_font->height; y++) {
        bool underlined = (cell.looks & M9_TEXT_UNDERLINE) && y == underline_y;
        uint8_t *pixel = s_row_pixels +
            ((size_t)y * M9_DISPLAY_WIDTH + (size_t)left) * M9_DISPLAY_BYTES_PER_PIXEL;

        for (int x = 0; x < s_font->width; x++) {
            int shade = underlined ? SHADES - 1 : coverage[y * s_font->width + x] / COVERAGE_PER_SHADE;
            memcpy(pixel, shades[shade], M9_DISPLAY_BYTES_PER_PIXEL);
            pixel += M9_DISPLAY_BYTES_PER_PIXEL;
        }
    }
}

// The font that belongs to a size of text. An unknown size gives the large one.
static const m9_font_t *font_for(m9_text_size_t size)
{
    switch (size) {
    case M9_TEXT_SIZE_MEDIUM:   return &M9_FONT_MEDIUM;
    case M9_TEXT_SIZE_SMALL:    return &M9_FONT_SMALL;
    default:                    return &M9_FONT_LARGE;
    }
}

// Fills the pixel buffer with the background colour, for `rows` pixel rows.
static void fill_with_background(int rows)
{
    uint8_t *pixel = s_row_pixels;
    for (int i = 0; i < M9_DISPLAY_WIDTH * rows; i++) {
        store_pixel(pixel, s_theme->background);
        pixel += M9_DISPLAY_BYTES_PER_PIXEL;
    }
}

// Gives the whole display the background colour, including the pixels
// around the grid that no text row covers.
static esp_err_t blank_display(void)
{
    fill_with_background(TALLEST_FONT_PIXELS);
    for (int y = 0; y < M9_DISPLAY_HEIGHT; y += TALLEST_FONT_PIXELS) {
        int height = M9_DISPLAY_HEIGHT - y;
        if (height > TALLEST_FONT_PIXELS) {
            height = TALLEST_FONT_PIXELS;
        }
        esp_err_t err = m9_display_draw(0, y, M9_DISPLAY_WIDTH, height, s_row_pixels);
        if (err != ESP_OK) {
            return err;
        }
    }
    return ESP_OK;
}

esp_err_t m9_textscreen_set_theme(m9_theme_t theme)
{
    if ((int)theme < 0 || theme >= M9_THEME_COUNT) {
        theme = M9_THEME_DEFAULT;
    }
    s_theme = &THEMES[theme];

    if (s_row_pixels == NULL) {
        // The screen is not in use yet; it starts in these colours.
        return ESP_OK;
    }
    esp_err_t err = blank_display();
    if (err != ESP_OK) {
        return err;
    }
    m9_textscreen_redraw_all();
    return m9_textscreen_flush();
}

esp_err_t m9_textscreen_set_size(m9_text_size_t size)
{
    if (s_row_pixels == NULL) {
        s_row_pixels = m9_display_alloc_pixels(M9_DISPLAY_WIDTH, TALLEST_FONT_PIXELS);
        if (s_row_pixels == NULL) {
            return ESP_ERR_NO_MEM;
        }
    }

    s_font = font_for(size);
    s_columns = M9_DISPLAY_WIDTH / s_font->width;
    s_rows = M9_DISPLAY_HEIGHT / s_font->height;
    s_left_margin = (M9_DISPLAY_WIDTH - s_columns * s_font->width) / 2;
    s_top_margin = (M9_DISPLAY_HEIGHT - s_rows * s_font->height) / 2;

    esp_err_t err = blank_display();
    if (err != ESP_OK) {
        return err;
    }
    s_cursor_visible = true;
    m9_textscreen_clear();
    return m9_textscreen_flush();
}

esp_err_t m9_textscreen_init(void)
{
    return m9_textscreen_set_size(M9_TEXT_SIZE_LARGE);
}

int m9_textscreen_columns(void)
{
    return s_columns;
}

int m9_textscreen_rows(void)
{
    return s_rows;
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

void m9_textscreen_set_cell(int row, int column, char character, uint8_t looks)
{
    if (row < 0 || row >= s_rows ||
        column < 0 || column >= s_columns) {
        return;
    }

    cell_t *cell = &s_cells[row][column];
    if (cell->character == character && cell->looks == looks) {
        return;
    }
    *cell = (cell_t){ character, looks };
    s_row_changed[row] = true;
}

// Returns `value`, or the nearest of the two bounds when it lies outside them.
static int limit(int value, int lowest, int highest)
{
    if (value < lowest) {
        return lowest;
    }
    return (value > highest) ? highest : value;
}

void m9_textscreen_set_cursor(int row, int column)
{
    row = limit(row, 0, s_rows - 1);
    column = limit(column, 0, s_columns - 1);
    if (row == s_cursor_row && column == s_cursor_column) {
        return;
    }

    s_row_changed[s_cursor_row] = true;
    s_cursor_row = row;
    s_cursor_column = column;
    s_row_changed[s_cursor_row] = true;
}

void m9_textscreen_show_cursor(bool visible)
{
    if (visible != s_cursor_visible) {
        s_cursor_visible = visible;
        s_row_changed[s_cursor_row] = true;
    }
}

void m9_textscreen_clear(void)
{
    for (int row = 0; row < s_rows; row++) {
        clear_row(row);
    }
    s_cursor_row = 0;
    s_cursor_column = 0;
}

void m9_textscreen_redraw_all(void)
{
    for (int row = 0; row < s_rows; row++) {
        s_row_changed[row] = true;
    }
}

esp_err_t m9_textscreen_flush(void)
{
    if (s_row_pixels == NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    for (int row = 0; row < s_rows; row++) {
        if (!s_row_changed[row]) {
            continue;
        }
        // Start from the background, for the pixels left and right of the grid.
        fill_with_background(s_font->height);
        for (int column = 0; column < s_columns; column++) {
            render_cell(row, column);
        }
        esp_err_t err = m9_display_draw(0, s_top_margin + row * s_font->height,
                                        M9_DISPLAY_WIDTH, s_font->height, s_row_pixels);
        if (err != ESP_OK) {
            return err;
        }
        s_row_changed[row] = false;
    }
    return ESP_OK;
}

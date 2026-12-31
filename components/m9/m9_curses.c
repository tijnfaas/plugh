// SPDX-License-Identifier: GPL-3.0-or-later
//
// See include/curses.h for what this is and why it exists.
//
// Besides the M9 keyboard, the USB serial port counts as a keyboard: what is
// typed in a serial monitor on a computer arrives as key presses. That makes
// testing from a computer easy.

#include "curses.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "driver/uart.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "m9_input.h"
#include "m9_keyboard.h"
#include "m9_textscreen.h"

#define SERIAL_UART             UART_NUM_0
// How often the keyboard is asked for a key while getch() waits. Short
// enough that a key press feels immediate, long enough that the processor
// idles in between.
#define KEY_POLL_INTERVAL_MS    20

// Bytes that mean something special when they arrive from the serial port.
#define SERIAL_CARRIAGE_RETURN  0x0D
#define SERIAL_LINEFEED         0x0A
#define SERIAL_BACKSPACE        0x08
#define SERIAL_DELETE           0x7F

// Value getch() returns for the Enter key.
#define CHAR_RETURN             0x0D

// Set by initscr(), from the size of the text screen at that moment.
int LINES;
int COLS;

// The window pointers only need to be distinct and not NULL.
static char s_window_storage[2];
WINDOW *stdscr = (WINDOW *)&s_window_storage[0];
WINDOW *curscr = (WINDOW *)&s_window_storage[1];

static int s_cursor_y;
static int s_cursor_x;
static chtype s_looks;

// How long getch() waits for a key; negative waits without limit.
static int s_wait_milliseconds = -1;

static m9_special_key_handler_t s_special_key_handler;
static bool s_report_screen_keys;

// --- Drawing -----------------------------------------------------------------

// Translates the attributes of curses to the looks of the text screen.
static uint8_t screen_looks(chtype looks)
{
    uint8_t result = M9_TEXT_NORMAL;
    if (looks & A_REVERSE) {
        result |= M9_TEXT_REVERSE;
    }
    if (looks & A_BOLD) {
        result |= M9_TEXT_BOLD;
    }
    if (looks & A_UNDERLINE) {
        result |= M9_TEXT_UNDERLINE;
    }
    if (looks & A_DIM) {
        result |= M9_TEXT_DIM;
    }
    if (looks & A_INPUT) {
        result |= M9_TEXT_INPUT;
    }
    return result;
}

// True when row `y`, column `x` is a cell of the screen.
static bool on_screen(int y, int x)
{
    return y >= 0 && y < LINES && x >= 0 && x < COLS;
}

// Moves the drawing position one cell on. At the end of a line it continues
// on the next one; in the bottom right corner it stays where it is.
static void advance_cursor(void)
{
    if (s_cursor_x < COLS - 1) {
        s_cursor_x++;
    } else if (s_cursor_y < LINES - 1) {
        s_cursor_x = 0;
        s_cursor_y++;
    }
}

// Besides emptying the screen, this takes over the current number of rows
// and columns of the text screen. PLUGH calls it again after every change of
// the size of the text; GlkTerm calls it once when it starts.
WINDOW *m9_curses_initscr(void)
{
    LINES = m9_textscreen_rows();
    COLS = m9_textscreen_columns();
    m9_curses_clear();
    return stdscr;
}

int m9_curses_endwin(void)
{
    return OK;
}

int m9_curses_move(int y, int x)
{
    if (!on_screen(y, x)) {
        return ERR;
    }
    s_cursor_y = y;
    s_cursor_x = x;
    return OK;
}

int m9_curses_addch(chtype ch)
{
    char character = (char)(ch & A_CHARTEXT);
    chtype looks = s_looks | (ch & ~A_CHARTEXT);

    m9_textscreen_set_cell(s_cursor_y, s_cursor_x, character, screen_looks(looks));
    advance_cursor();
    return OK;
}

int m9_curses_addstr(const char *text)
{
    for (const char *character = text; *character != '\0'; character++) {
        m9_curses_addch((unsigned char)*character);
    }
    return OK;
}

int m9_curses_clrtoeol(void)
{
    for (int x = s_cursor_x; x < COLS; x++) {
        m9_textscreen_set_cell(s_cursor_y, x, ' ', screen_looks(s_looks));
    }
    return OK;
}

int m9_curses_clear(void)
{
    m9_textscreen_clear();
    s_cursor_y = 0;
    s_cursor_x = 0;
    return OK;
}

int m9_curses_attrset(chtype looks)
{
    s_looks = looks & ~A_CHARTEXT;
    return OK;
}

int m9_curses_attron(chtype looks)
{
    s_looks |= looks & ~A_CHARTEXT;
    return OK;
}

int m9_curses_attroff(chtype looks)
{
    s_looks &= ~(looks & ~A_CHARTEXT);
    return OK;
}

int m9_curses_curs_set(int visibility)
{
    m9_textscreen_show_cursor(visibility != 0);
    return OK;
}

int m9_curses_refresh(void)
{
    m9_textscreen_set_cursor(s_cursor_y, s_cursor_x);
    return (m9_textscreen_flush() == ESP_OK) ? OK : ERR;
}

int m9_curses_redraw(void)
{
    m9_textscreen_redraw_all();
    return m9_curses_refresh();
}

// --- Input -------------------------------------------------------------------

void m9_input_set_special_key_handler(m9_special_key_handler_t handler)
{
    s_special_key_handler = handler;
}

void m9_input_report_screen_keys(bool report)
{
    s_report_screen_keys = report;
}

// Translates a key of the M9 keyboard to the value getch() returns for it.
// Returns ERR for a key that getch() does not report.
static int translate_keyboard_key(uint8_t code)
{
    switch (code) {
    case M9_KEY_ENTER:          return CHAR_RETURN;
    case M9_KEY_BACKSPACE:      return KEY_BACKSPACE;
    case M9_KEY_BACKSPACE_LONG: return KEY_BACKSPACE;
    case M9_KEY_LEFT:           return KEY_LEFT;
    case M9_KEY_RIGHT:          return KEY_RIGHT;
    case M9_KEY_UP:             return KEY_UP;
    case M9_KEY_DOWN:           return KEY_DOWN;
    // In a story the two keys without a meaning of their own page through
    // the text that has scrolled off the screen. GlkTerm does the paging;
    // it only needs the keys a terminal has for it. The screens of PLUGH
    // have nothing to page through.
    case M9_KEY_MAP:            return s_report_screen_keys ? ERR : KEY_PPAGE;
    case M9_KEY_LOCATION:       return s_report_screen_keys ? ERR : KEY_NPAGE;
    case M9_KEY_MESSAGE:        return s_report_screen_keys ? KEY_M9_MENU : ERR;
    case M9_KEY_BACK:           return s_report_screen_keys ? KEY_M9_BACK : ERR;
    case M9_KEY_HOME:           return s_report_screen_keys ? KEY_M9_HOME : ERR;
    default:
        break;
    }
    if (code >= 0x20 && code <= 0x7E) {
        return code;
    }
    return ERR;
}

// Checks the M9 keyboard once. Returns ERR when there is no key to report.
// A key without a meaning as text goes to the special key handler;
// `*special_key_handled` then becomes true.
static int read_keyboard(bool *special_key_handled)
{
    *special_key_handled = false;

    uint8_t code;
    if (!m9_keyboard_read_key(&code)) {
        return ERR;
    }

    int key = translate_keyboard_key(code);
    if (key == ERR && s_special_key_handler != NULL) {
        s_special_key_handler(code);
        *special_key_handled = true;
    }
    return key;
}

// A linefeed that directly follows a carriage return belongs to the same
// press of Enter on the serial port and is ignored.
static bool s_previous_serial_was_cr;

// Waits one poll interval for a byte from the serial port. Returns ERR when
// there is no key to report.
static int read_serial(void)
{
    uint8_t byte;
    if (uart_read_bytes(SERIAL_UART, &byte, 1, pdMS_TO_TICKS(KEY_POLL_INTERVAL_MS)) != 1) {
        return ERR;
    }

    bool linefeed_after_cr = (byte == SERIAL_LINEFEED && s_previous_serial_was_cr);
    s_previous_serial_was_cr = (byte == SERIAL_CARRIAGE_RETURN);
    if (linefeed_after_cr) {
        return ERR;
    }

    if (byte == SERIAL_CARRIAGE_RETURN || byte == SERIAL_LINEFEED) {
        return CHAR_RETURN;
    }
    if (byte == SERIAL_BACKSPACE || byte == SERIAL_DELETE) {
        return KEY_BACKSPACE;
    }
    if (byte >= 0x20 && byte <= 0x7E) {
        return byte;
    }
    return ERR;
}

int m9_curses_timeout(int milliseconds)
{
    s_wait_milliseconds = milliseconds;
    return OK;
}

int m9_curses_getch(void)
{
    // As in curses, waiting for a key first shows what has been drawn.
    m9_curses_refresh();

    int waited_milliseconds = 0;
    while (true) {
        bool special_key_handled;
        int key = read_keyboard(&special_key_handled);
        if (key != ERR) {
            return key;
        }
        // The handler may have changed something the caller must act on,
        // such as the size of the screen: stop waiting, as after a timeout.
        if (special_key_handled) {
            return ERR;
        }

        // Waiting for a serial byte doubles as the poll interval.
        key = read_serial();
        if (key != ERR) {
            return key;
        }

        waited_milliseconds += KEY_POLL_INTERVAL_MS;
        if (s_wait_milliseconds >= 0 && waited_milliseconds >= s_wait_milliseconds) {
            return ERR;
        }
    }
}

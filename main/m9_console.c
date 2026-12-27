// SPDX-License-Identifier: GPL-3.0-or-later

#include "m9_console.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "driver/uart.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "m9_keyboard.h"
#include "m9_textscreen.h"

#define SERIAL_UART             UART_NUM_0
#define KEY_POLL_INTERVAL_MS    20
#define OUTPUT_BUFFER_BYTES     256

#define MORE_PROMPT             "[more]"

// When a prompt leaves fewer columns than this on its line, the input gets a
// line of its own.
#define MIN_INPUT_COLUMNS       (M9_TEXTSCREEN_COLUMNS / 2)

// Codes used for input from either the keyboard or the serial port.
#define KEY_ENTER               0x0D
#define KEY_LINEFEED            0x0A
#define KEY_BACKSPACE           0x08
#define KEY_DELETE              0x7F

static m9_console_key_handler_t s_key_handler;

// --- Output ----------------------------------------------------------------

// The word being collected. It is put on the screen once it is complete, so
// that it can be moved to the next line as a whole when it does not fit.
static char s_word[M9_TEXTSCREEN_COLUMNS];
static int s_word_length;

// True when the current screen line was started by wrapping, not by a line
// break in the text. Spaces at the start of such a line are dropped.
static bool s_line_started_by_wrap;

// Screen lines written since the last input; drives the "[more]" prompt.
static int s_lines_since_input;

// True while output runs on without "[more]" prompts and display updates.
static bool s_fast_forward;

static uint8_t wait_for_key(void);

static void mirror_to_serial(const char *data, size_t length)
{
    uart_write_bytes(SERIAL_UART, data, length);
}

static void show_more_prompt(void)
{
    m9_textscreen_write(MORE_PROMPT);
    m9_textscreen_flush();

    wait_for_key();

    for (size_t i = 0; i < strlen(MORE_PROMPT); i++) {
        m9_textscreen_put_char('\b');
    }
    s_lines_since_input = 0;
}

// Bookkeeping for a screen line that has just been started.
static void count_new_line(bool started_by_wrap)
{
    s_line_started_by_wrap = started_by_wrap;
    s_lines_since_input++;
    if (!s_fast_forward && s_lines_since_input >= M9_TEXTSCREEN_ROWS - 1) {
        show_more_prompt();
    }
}

static void start_new_line(bool started_by_wrap)
{
    m9_textscreen_put_char('\n');
    count_new_line(started_by_wrap);
}

// Puts one character on the screen. The text screen moves to the next line
// by itself when a line is full; that counts as a wrap.
static void put_on_screen(char character)
{
    m9_textscreen_put_char(character);
    if (m9_textscreen_column() == 0) {
        count_new_line(true);
    }
}

static void flush_word(void)
{
    if (s_word_length == 0) {
        return;
    }

    bool fits = m9_textscreen_column() + s_word_length <= M9_TEXTSCREEN_COLUMNS;
    if (!fits && m9_textscreen_column() > 0) {
        start_new_line(true);
    }

    for (int i = 0; i < s_word_length; i++) {
        put_on_screen(s_word[i]);
    }
    s_word_length = 0;
}

static void add_to_word(char character)
{
    if (s_word_length == M9_TEXTSCREEN_COLUMNS) {
        flush_word();   // a word wider than the screen is cut
    }
    s_word[s_word_length++] = character;
}

static void output_character(char character)
{
    unsigned char byte = (unsigned char)character;

    if (character == '\n') {
        flush_word();
        start_new_line(false);
    } else if (character == '\r') {
        // Line ends are handled by '\n'.
    } else if (character == ' ') {
        flush_word();
        bool at_wrapped_line_start = m9_textscreen_column() == 0 && s_line_started_by_wrap;
        if (!at_wrapped_line_start) {
            put_on_screen(' ');
        }
    } else if (byte >= 0x20 && byte <= 0x7E) {
        add_to_word(character);
    } else if (byte >= 0xC0) {
        // First byte of a character outside ASCII (UTF-8). The font has no
        // glyph for it; show a placeholder.
        add_to_word('?');
    }
    // Other bytes (control codes, later bytes of a UTF-8 character) are dropped.
}

// Write function of the console stream.
static int console_write(void *cookie, const char *data, int size)
{
    (void)cookie;

    mirror_to_serial(data, (size_t)size);
    for (int i = 0; i < size; i++) {
        output_character(data[i]);
    }
    if (!s_fast_forward) {
        m9_textscreen_flush();
    }
    return size;
}

// --- Input -----------------------------------------------------------------

// The line that was typed last, handed out to the reader piece by piece.
static char s_line[M9_TEXTSCREEN_COLUMNS + 1];
static int s_line_length;
static int s_line_position;

// A linefeed that directly follows a carriage return is part of the same
// Enter press on the serial port and is ignored.
static bool s_previous_serial_was_cr;

// Reads one byte from the serial port. Returns false when none arrived
// within the poll interval.
static bool read_serial_key(uint8_t *code)
{
    uint8_t byte;
    if (uart_read_bytes(SERIAL_UART, &byte, 1, pdMS_TO_TICKS(KEY_POLL_INTERVAL_MS)) != 1) {
        return false;
    }

    bool linefeed_after_cr = (byte == KEY_LINEFEED && s_previous_serial_was_cr);
    s_previous_serial_was_cr = (byte == KEY_ENTER);
    if (linefeed_after_cr) {
        return false;
    }

    *code = (byte == KEY_LINEFEED) ? KEY_ENTER : byte;
    return true;
}

static bool is_console_key(uint8_t code)
{
    return code == KEY_ENTER || code == KEY_BACKSPACE || code == KEY_DELETE ||
           code == M9_KEY_BACKSPACE_LONG || (code >= 0x20 && code <= 0x7E);
}

// Waits for the next key the console uses itself. Other keys from the M9
// keyboard are passed to the key handler.
static uint8_t wait_for_key(void)
{
    while (true) {
        uint8_t code;

        if (m9_keyboard_read_key(&code)) {
            if (is_console_key(code)) {
                return code;
            }
            if (s_key_handler != NULL) {
                s_key_handler(code);
            }
            continue;
        }

        // Waiting for a serial byte doubles as the poll interval.
        if (read_serial_key(&code) && is_console_key(code)) {
            return code;
        }
    }
}

// Lets the user type one line and stores it, with a closing '\n', in s_line.
static void edit_line(void)
{
    s_fast_forward = false;
    flush_word();
    m9_textscreen_flush();
    s_lines_since_input = 0;

    // The line being typed stays on one screen line. After a long prompt
    // there is little room left on that line; continue on the next one.
    if (M9_TEXTSCREEN_COLUMNS - 1 - m9_textscreen_column() < MIN_INPUT_COLUMNS) {
        m9_textscreen_put_char('\n');
        m9_textscreen_flush();
    }
    int room = M9_TEXTSCREEN_COLUMNS - 1 - m9_textscreen_column();
    int length = 0;

    while (true) {
        uint8_t code = wait_for_key();

        if (code == KEY_ENTER) {
            break;
        }

        if (code == KEY_BACKSPACE || code == KEY_DELETE || code == M9_KEY_BACKSPACE_LONG) {
            if (length > 0) {
                length--;
                m9_textscreen_put_char('\b');
                mirror_to_serial("\b \b", 3);
            }
        } else if (length < room) {
            s_line[length++] = (char)code;
            m9_textscreen_put_char((char)code);
            mirror_to_serial((const char *)&code, 1);
        }
        m9_textscreen_flush();
    }

    s_line[length++] = '\n';
    s_line_length = length;
    s_line_position = 0;

    m9_textscreen_put_char('\n');
    m9_textscreen_flush();
    mirror_to_serial("\r\n", 2);
    s_line_started_by_wrap = false;
    s_lines_since_input = 0;
}

// Read function of the console stream.
static int console_read(void *cookie, char *buffer, int size)
{
    (void)cookie;

    if (size <= 0) {
        return 0;
    }
    if (s_line_position == s_line_length) {
        edit_line();
    }

    int available = s_line_length - s_line_position;
    int count = (size < available) ? size : available;
    memcpy(buffer, s_line + s_line_position, (size_t)count);
    s_line_position += count;
    return count;
}

// --- Set-up ----------------------------------------------------------------

void m9_console_fast_forward_until_input(void)
{
    s_fast_forward = true;
}

void m9_console_set_key_handler(m9_console_key_handler_t handler)
{
    s_key_handler = handler;
}

esp_err_t m9_console_attach_to_this_task(void)
{
    FILE *input = funopen(NULL, console_read, NULL, NULL, NULL);
    FILE *output = funopen(NULL, NULL, console_write, NULL, NULL);
    if (input == NULL || output == NULL) {
        return ESP_ERR_NO_MEM;
    }

    // Output is collected per line; a program that wants a prompt without a
    // line end to appear flushes its output, as terminal programs do.
    setvbuf(output, NULL, _IOLBF, OUTPUT_BUFFER_BYTES);

    // In ESP-IDF every task has its own standard streams.
    stdin = input;
    stdout = output;
    return ESP_OK;
}

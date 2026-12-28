// SPDX-License-Identifier: GPL-3.0-or-later

#include "transfer_screen.h"

#include <stdio.h>

#include "curses.h"
#include "m9_input.h"
#include "transfer_server.h"
#include "ui.h"
#include "wifi.h"

#define SCREEN_TITLE        "Transfer"

// Layout of the screen, in text rows.
#define INTRO_ROW           2
#define ADDRESS_ROW         4
#define CODE_ROW            6
#define EVENT_ROW           8

// How often the screen looks whether the page did something, in milliseconds.
#define REFRESH_INTERVAL_MS 500

// Room for one line of text on the widest screen, including the closing zero.
#define LINE_BYTES          64

static void draw_screen(const char *code, const char *event)
{
    char line[LINE_BYTES];

    ui_draw_frame(SCREEN_TITLE, "", "Back: stop and return");
    ui_put_text(INTRO_ROW, 1, "Open in a browser on this network:");

    snprintf(line, sizeof(line), "http://%s", wifi_address());
    attrset(A_BOLD);
    ui_put_text(ADDRESS_ROW, 1, line);
    attrset(A_NORMAL);

    ui_put_text(CODE_ROW, 1, "Code:");
    attrset(A_BOLD);
    ui_put_text(CODE_ROW, 7, code);
    attrset(A_NORMAL);

    attrset(A_DIM);
    ui_put_text(EVENT_ROW, 1, event);
    attrset(A_NORMAL);
}

ui_left_t transfer_screen_show(void)
{
    curs_set(0);
    m9_input_report_screen_keys(true);

    if (!wifi_is_connected()) {
        return ui_show_message(SCREEN_TITLE, "There is no Wi-Fi connection.",
                               "Connect first, under Wi-Fi.");
    }
    if (!transfer_server_start()) {
        return ui_show_message(SCREEN_TITLE, "The transfer page could not be", "started.");
    }

    char code[TRANSFER_CODE_BYTES];
    char event[TRANSFER_EVENT_BYTES];
    unsigned shown_status = transfer_server_status(code, event);
    draw_screen(code, event);

    // Wake up regularly to show what the page did.
    ui_left_t left;
    timeout(REFRESH_INTERVAL_MS);
    while (true) {
        int key = getch();
        if (key == KEY_M9_BACK) {
            left = UI_LEFT_BACK;
            break;
        }
        if (key == KEY_M9_HOME) {
            left = UI_LEFT_HOME;
            break;
        }

        unsigned status = transfer_server_status(code, event);
        if (status != shown_status) {
            shown_status = status;
            draw_screen(code, event);
        }
    }
    timeout(-1);

    transfer_server_stop();
    return left;
}

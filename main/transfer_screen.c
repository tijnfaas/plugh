// SPDX-License-Identifier: GPL-3.0-or-later
//
// The transfer screen. See transfer_screen.h.
//
// The web server runs in a task of its own. This screen starts and stops it,
// and asks it every half second whether something happened, to show it. The
// screen itself never touches the stories.

#include "transfer_screen.h"

#include <stdio.h>

#include "curses.h"
#include "m9_input.h"
#include "transfer_server.h"
#include "ui.h"
#include "wifi.h"
#include "wifi_auto.h"
#include "wifi_store.h"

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

// Draws the whole screen: the address to open, the code to type there, and
// what the page did last.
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

// How the player left the message that says why there is no connection.
static ui_left_t s_left_message;

// Shows a line of text below the title while something takes a moment.
static void show_progress(const char *text)
{
    ui_draw_frame(SCREEN_TITLE, "", "");
    ui_put_text(INTRO_ROW, 1, text);
    refresh();
}

// Connects to the strongest network in range whose password is remembered,
// so that the player who has connected before does not have to do so again.
// Returns true when there is a connection. Otherwise it has told the player
// why not; s_left_message says how they left that message.
static bool connect_to_remembered_network(void)
{
    char ssid[WIFI_SSID_BYTES];
    char password[WIFI_PASSWORD_BYTES];

    show_progress("Looking for a known network...");
    if (!wifi_auto_find(ssid, password)) {
        s_left_message = ui_show_message(SCREEN_TITLE, "No known Wi-Fi network in range.",
                                         "Connect first, under Wi-Fi.");
        return false;
    }

    char line[LINE_BYTES];
    snprintf(line, sizeof(line), "Connecting to %s...", ssid);
    show_progress(line);

    switch (wifi_connect(ssid, password)) {
    case WIFI_RESULT_CONNECTED:
        return true;
    case WIFI_RESULT_WRONG_PASSWORD:
        // Ask again under Wi-Fi, instead of failing with the same one.
        wifi_store_forget(ssid);
        s_left_message = ui_show_message(SCREEN_TITLE, "The saved password is not right.",
                                         "Connect again, under Wi-Fi.");
        return false;
    default:
        s_left_message = ui_show_message(SCREEN_TITLE, "Could not connect.",
                                         "Try again, or connect under Wi-Fi.");
        return false;
    }
}

ui_left_t transfer_screen_show(void)
{
    curs_set(0);
    m9_input_report_screen_keys(true);

    if (!wifi_is_connected() && !connect_to_remembered_network()) {
        // The player has read why not, and how they left that message.
        return s_left_message;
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

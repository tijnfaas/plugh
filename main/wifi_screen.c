// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Wi-Fi screen. See wifi_screen.h.
//
// Looking for networks and connecting each take a few seconds, during which
// nothing else runs in this task. The screen shows a line of text first, so
// that the player sees what the M9 is waiting for.

#include "wifi_screen.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "curses.h"
#include "m9_input.h"
#include "ui.h"
#include "wifi.h"
#include "wifi_store.h"

#define SCREEN_TITLE        "Wi-Fi"

// Layout of the screen, in text rows.
#define FIRST_LIST_ROW      2
#define ROWS_BELOW_LIST     2       // an empty row and the row with the keys
#define MESSAGE_ROW         2
#define PASSWORD_ROW        4

// Most networks that are listed.
#define NETWORKS_MAXIMUM    20

// The widest label behind a network, and the width of the signal bars.
#define LABEL_WIDTH         9       // "connected"
#define SIGNAL_WIDTH        4

// Room for one line of text on the widest screen, including the closing zero.
#define LINE_BYTES          64

static wifi_network_t s_networks[NETWORKS_MAXIMUM];
static int s_network_count;

// --- Messages ----------------------------------------------------------------

// Shows a line of text below the title while something takes a moment.
static void show_progress(const char *text)
{
    ui_draw_frame(SCREEN_TITLE, "", "");
    ui_put_text(MESSAGE_ROW, 1, text);
    refresh();
}

// --- The list of networks ----------------------------------------------------

// The number of networks that fit on the screen at the current size of text.
static int list_rows(void)
{
    return LINES - FIRST_LIST_ROW - ROWS_BELOW_LIST;
}

// The strength of a signal as four characters, from "#..." to "####".
static const char *signal_bars(int signal_dbm)
{
    if (signal_dbm >= -55) {
        return "####";
    }
    if (signal_dbm >= -67) {
        return "###.";
    }
    if (signal_dbm >= -78) {
        return "##..";
    }
    return "#...";
}

// What the list says behind a network.
static const char *label_for(const wifi_network_t *network)
{
    char password[WIFI_PASSWORD_BYTES];

    if (wifi_is_connected() && strcmp(wifi_connected_ssid(), network->ssid) == 0) {
        return "connected";
    }
    if (!network->secured) {
        return "open";
    }
    if (wifi_store_find(network->ssid, password)) {
        return "saved";
    }
    return "";
}

// Draws one network on `row`: its name, a label and the strength of its
// signal. The selected network is drawn as a bar.
static void draw_network(int row, const wifi_network_t *network, bool selected)
{
    int signal_column = COLS - SIGNAL_WIDTH - 1;
    int label_column = signal_column - 1 - LABEL_WIDTH;
    int name_room = label_column - 2;

    char name[WIFI_SSID_BYTES];
    strcpy(name, network->ssid);
    if ((int)strlen(name) > name_room) {
        name[name_room] = '\0';
    }

    attrset(selected ? A_REVERSE : A_NORMAL);
    ui_fill_row(row);
    ui_put_text(row, 1, name);
    attrset(selected ? A_REVERSE : A_DIM);
    ui_put_text(row, label_column, label_for(network));
    ui_put_text(row, signal_column, signal_bars(network->signal_dbm));
    attrset(A_NORMAL);
}

// Draws the part of the list that fits on the screen, starting with the
// network `first_shown`. Rows below the last network are emptied.
static void draw_list(int first_shown, int selected)
{
    for (int row = 0; row < list_rows(); row++) {
        int index = first_shown + row;
        if (index < s_network_count) {
            draw_network(FIRST_LIST_ROW + row, &s_networks[index], index == selected);
        } else {
            ui_fill_row(FIRST_LIST_ROW + row);
        }
    }
}

// --- Typing a password ---------------------------------------------------------

// Shows the password as far as it fits, with the cursor behind it. A longer
// password shows its end, which is where the player is typing.
static void draw_password(const char *password)
{
    int room = COLS - 3;
    int length = (int)strlen(password);
    const char *shown = (length > room) ? password + (length - room) : password;

    ui_fill_row(PASSWORD_ROW);
    attrset(A_INPUT);
    ui_put_text(PASSWORD_ROW, 1, shown);
    attrset(A_NORMAL);
    move(PASSWORD_ROW, 1 + (int)strlen(shown));
}

// How asking for a password ended.
typedef enum {
    PASSWORD_TYPED,
    PASSWORD_CANCELLED,     // with the Back key
    PASSWORD_LEFT_HOME,     // with the Home key
} password_answer_t;

// Asks for the password of a network. The password is shown while typing:
// on this small keyboard that prevents mistakes, and the screen is easy to
// keep out of sight. Fills `password`, a buffer of WIFI_PASSWORD_BYTES.
static password_answer_t ask_password(const char *ssid, char *password)
{
    char question[LINE_BYTES];
    snprintf(question, sizeof(question), "Password for %s:", ssid);

    ui_draw_frame(SCREEN_TITLE, "", "Enter: connect   Back: cancel");
    ui_put_text(MESSAGE_ROW, 1, question);

    size_t length = 0;
    password[0] = '\0';
    curs_set(1);

    password_answer_t answer;
    while (true) {
        draw_password(password);
        int key = getch();

        if (key == UI_KEY_ENTER) {
            answer = PASSWORD_TYPED;
            break;
        } else if (key == KEY_M9_BACK) {
            answer = PASSWORD_CANCELLED;
            break;
        } else if (key == KEY_M9_HOME) {
            answer = PASSWORD_LEFT_HOME;
            break;
        } else if (key == KEY_BACKSPACE) {
            if (length > 0) {
                length--;
                password[length] = '\0';
            }
        } else if (key >= 0x20 && key <= 0x7E && length < WIFI_PASSWORD_BYTES - 1) {
            password[length] = (char)key;
            length++;
            password[length] = '\0';
        }
    }

    curs_set(0);
    return answer;
}

// --- Connecting ----------------------------------------------------------------

// Connects to a network, asking for its password when it is not remembered,
// and tells the player how that went. Returns how the player left: back to
// the list of networks, or home.
static ui_left_t connect_to(const wifi_network_t *network)
{
    char password[WIFI_PASSWORD_BYTES] = "";
    bool remembered = false;

    if (network->secured) {
        remembered = wifi_store_find(network->ssid, password);
        if (!remembered) {
            password_answer_t answer = ask_password(network->ssid, password);
            if (answer != PASSWORD_TYPED) {
                return (answer == PASSWORD_LEFT_HOME) ? UI_LEFT_HOME : UI_LEFT_BACK;
            }
        }
    }

    char line[LINE_BYTES];
    snprintf(line, sizeof(line), "Connecting to %s...", network->ssid);
    show_progress(line);

    switch (wifi_connect(network->ssid, password)) {
    case WIFI_RESULT_CONNECTED:
        wifi_store_remember(network->ssid, password);
        snprintf(line, sizeof(line), "Address: %s", wifi_address());
        return ui_show_message(SCREEN_TITLE, "Connected.", line);
    case WIFI_RESULT_WRONG_PASSWORD:
        if (remembered) {
            // Ask again next time, instead of failing with the same one.
            wifi_store_forget(network->ssid);
            return ui_show_message(SCREEN_TITLE, "The saved password is not right.",
                                   "Choose the network again to type it.");
        }
        return ui_show_message(SCREEN_TITLE, "The password is not right.", "");
    case WIFI_RESULT_NOT_FOUND:
        return ui_show_message(SCREEN_TITLE, "The network is out of range.", "");
    default:
        return ui_show_message(SCREEN_TITLE, "Could not connect.", "");
    }
}

// Forgets the password of a network, and leaves the network when PLUGH is
// connected to it. Does nothing for a network that is not remembered.
// Returns how the player left the message about it.
static ui_left_t forget(const wifi_network_t *network)
{
    char password[WIFI_PASSWORD_BYTES];
    if (!wifi_store_find(network->ssid, password)) {
        return UI_LEFT_BACK;
    }

    if (wifi_is_connected() && strcmp(wifi_connected_ssid(), network->ssid) == 0) {
        wifi_disconnect();
    }
    wifi_store_forget(network->ssid);

    char line[LINE_BYTES];
    snprintf(line, sizeof(line), "Forgot %s.", network->ssid);
    return ui_show_message(SCREEN_TITLE, line, "");
}

// --- The screen ----------------------------------------------------------------

ui_left_t wifi_screen_show(void)
{
    curs_set(0);
    timeout(-1);
    m9_input_report_screen_keys(true);

    show_progress("Looking for networks...");
    s_network_count = wifi_scan(s_networks, NETWORKS_MAXIMUM);
    if (s_network_count < 0) {
        return ui_show_message(SCREEN_TITLE, "Wi-Fi could not be started.", "");
    }
    if (s_network_count == 0) {
        return ui_show_message(SCREEN_TITLE, "No networks found.", "");
    }

    int selected = 0;
    int first_shown = 0;
    bool frame_needed = true;

    while (true) {
        if (frame_needed) {
            ui_draw_frame(SCREEN_TITLE, "", "Enter: join  Bksp: forget  Back: return");
            frame_needed = false;
        }

        // Scroll the list so that the selected network is on the screen.
        if (selected < first_shown) {
            first_shown = selected;
        }
        if (selected >= first_shown + list_rows()) {
            first_shown = selected - list_rows() + 1;
        }
        draw_list(first_shown, selected);

        int key = getch();
        if (key == KEY_M9_BACK) {
            return UI_LEFT_BACK;
        } else if (key == KEY_M9_HOME) {
            return UI_LEFT_HOME;
        } else if (key == KEY_UP) {
            selected = (selected == 0) ? s_network_count - 1 : selected - 1;
        } else if (key == KEY_DOWN) {
            selected = (selected + 1) % s_network_count;
        } else if (key == UI_KEY_ENTER || key == KEY_BACKSPACE) {
            const wifi_network_t *network = &s_networks[selected];
            ui_left_t left = (key == UI_KEY_ENTER) ? connect_to(network) : forget(network);
            if (left == UI_LEFT_HOME) {
                return UI_LEFT_HOME;
            }
            frame_needed = true;
        }
    }
}

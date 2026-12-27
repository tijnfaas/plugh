// SPDX-License-Identifier: GPL-3.0-or-later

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

// Shows one or two lines of text below the title. Pass "" for no second line.
static void show_message(const char *first_line, const char *second_line, const char *hint)
{
    ui_draw_frame(SCREEN_TITLE, "", hint);
    ui_put_text(MESSAGE_ROW, 1, first_line);
    ui_put_text(MESSAGE_ROW + 1, 1, second_line);
    refresh();
}

// Shows a message and waits until the player presses Enter or Map.
static void show_message_and_wait(const char *first_line, const char *second_line)
{
    show_message(first_line, second_line, "Enter: back");
    int key;
    do {
        key = getch();
    } while (key != UI_KEY_ENTER && key != KEY_M9_MAP);
}

// --- The list of networks ----------------------------------------------------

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

// Asks for the password of a network. The password is shown while typing:
// on this small keyboard that prevents mistakes, and the screen is easy to
// keep out of sight. Fills `password`, a buffer of WIFI_PASSWORD_BYTES.
// Returns false when the player cancels with the Map key.
static bool ask_password(const char *ssid, char *password)
{
    char question[LINE_BYTES];
    snprintf(question, sizeof(question), "Password for %s:", ssid);

    ui_draw_frame(SCREEN_TITLE, "", "Enter: connect   Map: cancel");
    ui_put_text(MESSAGE_ROW, 1, question);

    size_t length = 0;
    password[0] = '\0';
    curs_set(1);

    bool accepted = false;
    while (true) {
        draw_password(password);
        int key = getch();

        if (key == UI_KEY_ENTER) {
            accepted = true;
            break;
        } else if (key == KEY_M9_MAP) {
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
    return accepted;
}

// --- Connecting ----------------------------------------------------------------

// Connects to a network, asking for its password when it is not remembered,
// and tells the player how that went.
static void connect_to(const wifi_network_t *network)
{
    char password[WIFI_PASSWORD_BYTES] = "";
    bool remembered = false;

    if (network->secured) {
        remembered = wifi_store_find(network->ssid, password);
        if (!remembered && !ask_password(network->ssid, password)) {
            return;
        }
    }

    char line[LINE_BYTES];
    snprintf(line, sizeof(line), "Connecting to %s...", network->ssid);
    show_message(line, "", "");

    switch (wifi_connect(network->ssid, password)) {
    case WIFI_RESULT_CONNECTED:
        wifi_store_remember(network->ssid, password);
        snprintf(line, sizeof(line), "Address: %s", wifi_address());
        show_message_and_wait("Connected.", line);
        break;
    case WIFI_RESULT_WRONG_PASSWORD:
        if (remembered) {
            // Ask again next time, instead of failing with the same one.
            wifi_store_forget(network->ssid);
            show_message_and_wait("The saved password is not right.",
                                  "Choose the network again to type it.");
        } else {
            show_message_and_wait("The password is not right.", "");
        }
        break;
    case WIFI_RESULT_NOT_FOUND:
        show_message_and_wait("The network is out of range.", "");
        break;
    default:
        show_message_and_wait("Could not connect.", "");
        break;
    }
}

// Forgets the password of a network, and leaves the network when PLUGH is
// connected to it. Does nothing for a network that is not remembered.
static void forget(const wifi_network_t *network)
{
    char password[WIFI_PASSWORD_BYTES];
    if (!wifi_store_find(network->ssid, password)) {
        return;
    }

    if (wifi_is_connected() && strcmp(wifi_connected_ssid(), network->ssid) == 0) {
        wifi_disconnect();
    }
    wifi_store_forget(network->ssid);

    char line[LINE_BYTES];
    snprintf(line, sizeof(line), "Forgot %s.", network->ssid);
    show_message_and_wait(line, "");
}

// --- The screen ----------------------------------------------------------------

void wifi_screen_show(void)
{
    curs_set(0);
    timeout(-1);
    m9_input_report_map_key(true);

    show_message("Looking for networks...", "", "");
    s_network_count = wifi_scan(s_networks, NETWORKS_MAXIMUM);
    if (s_network_count < 0) {
        show_message_and_wait("Wi-Fi could not be started.", "");
        return;
    }
    if (s_network_count == 0) {
        show_message_and_wait("No networks found.", "");
        return;
    }

    int selected = 0;
    int first_shown = 0;
    bool frame_needed = true;

    while (true) {
        if (frame_needed) {
            ui_draw_frame(SCREEN_TITLE, "", "Enter: connect  Bksp: forget  Map: back");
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
        if (key == KEY_M9_MAP) {
            break;
        } else if (key == KEY_UP) {
            selected = (selected == 0) ? s_network_count - 1 : selected - 1;
        } else if (key == KEY_DOWN) {
            selected = (selected + 1) % s_network_count;
        } else if (key == UI_KEY_ENTER) {
            connect_to(&s_networks[selected]);
            frame_needed = true;
        } else if (key == KEY_BACKSPACE) {
            forget(&s_networks[selected]);
            frame_needed = true;
        }
    }
}

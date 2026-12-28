// SPDX-License-Identifier: GPL-3.0-or-later
//
// The remembered Wi-Fi networks. See wifi_store.h.
//
// The file is read whole for every question and written whole for every
// change, like the settings: there are at most eight lines.

#include "wifi_store.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>

#include "m9_sdcard.h"
#include "wifi.h"

#define STORE_FILE          M9_SDCARD_MOUNT_POINT "/plugh/wifi.txt"

// Most networks that are remembered.
#define NETWORKS_MAXIMUM    8

// Room for one line of the file: name, tab, password, end of line, zero.
#define LINE_BYTES          (WIFI_SSID_BYTES + WIFI_PASSWORD_BYTES + 2)

typedef struct {
    char ssid[WIFI_SSID_BYTES];
    char password[WIFI_PASSWORD_BYTES];
} remembered_t;

// Reads the file into `networks`, a list of NETWORKS_MAXIMUM entries, in
// the order of the file: remembered longest ago first. Returns how many
// there are. Lines that do not have the form of the file are skipped.
static int read_networks(remembered_t *networks)
{
    FILE *file = fopen(STORE_FILE, "r");
    if (file == NULL) {
        return 0;
    }

    int count = 0;
    char line[LINE_BYTES];
    while (count < NETWORKS_MAXIMUM && fgets(line, sizeof(line), file) != NULL) {
        line[strcspn(line, "\r\n")] = '\0';
        char *tab = strchr(line, '\t');
        if (tab == NULL) {
            continue;
        }
        *tab = '\0';
        const char *password = tab + 1;
        if (line[0] == '\0' || strlen(line) >= WIFI_SSID_BYTES ||
            strlen(password) >= WIFI_PASSWORD_BYTES) {
            continue;
        }
        strcpy(networks[count].ssid, line);
        strcpy(networks[count].password, password);
        count++;
    }
    fclose(file);
    return count;
}

// Writes the file with these networks, replacing what was in it.
static bool write_networks(const remembered_t *networks, int count)
{
    FILE *file = fopen(STORE_FILE, "w");
    if (file == NULL) {
        printf("Could not write %s: %s\n", STORE_FILE, strerror(errno));
        return false;
    }
    bool written = true;
    for (int i = 0; i < count; i++) {
        written = fprintf(file, "%s\t%s\n", networks[i].ssid, networks[i].password) > 0 && written;
    }
    return (fclose(file) == 0) && written;
}

// Takes the network called `ssid` out of the list, closing the gap.
// Returns the new number of networks.
static int remove_network(remembered_t *networks, int count, const char *ssid)
{
    int kept = 0;
    for (int i = 0; i < count; i++) {
        if (strcmp(networks[i].ssid, ssid) != 0) {
            networks[kept] = networks[i];
            kept++;
        }
    }
    return kept;
}

bool wifi_store_find(const char *ssid, char *password)
{
    remembered_t networks[NETWORKS_MAXIMUM];
    int count = read_networks(networks);
    for (int i = 0; i < count; i++) {
        if (strcmp(networks[i].ssid, ssid) == 0) {
            strcpy(password, networks[i].password);
            return true;
        }
    }
    return false;
}

bool wifi_store_remember(const char *ssid, const char *password)
{
    // A tab or a line end in a name or password would break the file.
    if (strlen(ssid) >= WIFI_SSID_BYTES || strlen(password) >= WIFI_PASSWORD_BYTES ||
        strpbrk(ssid, "\t\r\n") != NULL || strpbrk(password, "\t\r\n") != NULL) {
        return false;
    }

    remembered_t networks[NETWORKS_MAXIMUM];
    int count = read_networks(networks);
    count = remove_network(networks, count, ssid);
    if (count == NETWORKS_MAXIMUM) {
        // Full: drop the first one, which was remembered longest ago.
        char oldest[WIFI_SSID_BYTES];
        strcpy(oldest, networks[0].ssid);
        count = remove_network(networks, count, oldest);
    }

    strcpy(networks[count].ssid, ssid);
    strcpy(networks[count].password, password);
    return write_networks(networks, count + 1);
}

void wifi_store_forget(const char *ssid)
{
    remembered_t networks[NETWORKS_MAXIMUM];
    int count = read_networks(networks);
    int kept = remove_network(networks, count, ssid);
    if (kept != count) {
        write_networks(networks, kept);
    }
}

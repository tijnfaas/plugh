// SPDX-License-Identifier: GPL-3.0-or-later
//
// PLUGH: interactive fiction for the Elecrow ThinkNode M9, next to MeshCore.
//
// This firmware lives in the second firmware slot (app1). In its current
// state it is a hardware test bench:
//
//   - At start it records itself (app1) in otadata, so that a software
//     restart of this firmware comes back here.
//   - It tests the built-in SD card: mount, list, write and read back.
//   - It reports the working memory, including the extra 8 MB (PSRAM).
//   - Typed text appears on the display; every key is also printed on the
//     serial port.
//   - The Chat key hands over to MeshCore (app0), which then runs until the
//     device is switched off and on again.
//
// Commands on the serial port (115200 baud):
//   m  hand over to MeshCore
//   s  print the status

#include <dirent.h>
#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "driver/uart.h"
#include "esp_err.h"
#include "esp_heap_caps.h"
#include "esp_ota_ops.h"
#include "esp_partition.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "m9_board.h"
#include "m9_display.h"
#include "m9_keyboard.h"
#include "m9_sdcard.h"
#include "m9_textscreen.h"

#define CONSOLE_UART            UART_NUM_0
#define CONSOLE_RX_BUFFER       256
#define POLL_INTERVAL_MS        20
#define HEARTBEAT_INTERVAL_MS   5000

// Folder on the SD card that belongs to this firmware.
#define PLUGH_FOLDER            M9_SDCARD_MOUNT_POINT "/plugh"
#define SELFTEST_FILE           PLUGH_FOLDER "/selftest.txt"
#define SELFTEST_TEXT           "A hollow voice says \"Plugh\"."

// At most this many root entries of the SD card are listed on the serial port.
#define MAX_LISTED_ENTRIES      30

// True once the display shows the text screen.
static bool s_screen_ready;

// --- Reporting -------------------------------------------------------------

// Prints one line on the serial port and, when available, on the display.
static void report(const char *line)
{
    printf("%s\n", line);
    if (s_screen_ready) {
        m9_textscreen_write(line);
        m9_textscreen_put_char('\n');
        m9_textscreen_flush();
    }
}

static const char *reset_reason_name(esp_reset_reason_t reason)
{
    switch (reason) {
    case ESP_RST_POWERON:   return "power-on";
    case ESP_RST_EXT:       return "external pin";
    case ESP_RST_SW:        return "software restart";
    case ESP_RST_PANIC:     return "panic";
    case ESP_RST_INT_WDT:   return "interrupt watchdog";
    case ESP_RST_TASK_WDT:  return "task watchdog";
    case ESP_RST_WDT:       return "other watchdog";
    case ESP_RST_DEEPSLEEP: return "wake from deep sleep";
    case ESP_RST_BROWNOUT:  return "brownout";
    default:                return "other";
    }
}

// Name of a key that has no printable character, or NULL for printable keys.
static const char *special_key_name(uint8_t code)
{
    switch (code) {
    case M9_KEY_BACKSPACE:      return "backspace";
    case M9_KEY_ENTER:          return "enter";
    case M9_KEY_CHAT:           return "chat";
    case M9_KEY_HOME:           return "home";
    case M9_KEY_MAP:            return "map";
    case M9_KEY_BACKSPACE_LONG: return "backspace (long press)";
    case M9_KEY_LEFT:           return "left";
    case M9_KEY_UP:             return "up";
    case M9_KEY_DOWN:           return "down";
    case M9_KEY_RIGHT:          return "right";
    default:                    return NULL;
    }
}

static void print_key(uint8_t code)
{
    const char *name = special_key_name(code);
    if (name != NULL) {
        printf("key 0x%02X  %s\n", code, name);
    } else if (code >= 0x20 && code <= 0x7E) {
        printf("key 0x%02X  '%c'\n", code, code);
    } else {
        printf("key 0x%02X  (unknown)\n", code);
    }
}

static void print_slot(const char *role, const esp_partition_t *slot)
{
    if (slot == NULL) {
        printf("  %-9s (not found)\n", role);
        return;
    }
    printf("  %-9s %s at 0x%06x\n", role, slot->label, (unsigned)slot->address);
}

static void print_status(void)
{
    printf("\n--- PLUGH status ---\n");
    printf("  reset reason: %s\n", reset_reason_name(esp_reset_reason()));
    print_slot("running", esp_ota_get_running_partition());
    print_slot("recorded", esp_ota_get_boot_partition());
    if (m9_keyboard_address() != 0) {
        printf("  keyboard  found at I2C address 0x%02X\n", m9_keyboard_address());
    } else {
        printf("  keyboard  not found\n");
    }
    printf("  display   %s\n", s_screen_ready ? "on" : "not available");
    printf("  SD card   %s\n", m9_sdcard_is_mounted() ? "mounted" : "not mounted");
    printf("  serial commands: m = hand over to MeshCore, s = status\n");
    printf("  M9 keyboard: Chat key = hand over to MeshCore\n\n");
}

// --- Dual boot -------------------------------------------------------------

static const esp_partition_t *find_slot(esp_partition_subtype_t subtype)
{
    return esp_partition_find_first(ESP_PARTITION_TYPE_APP, subtype, NULL);
}

// Records `slot` in otadata as the slot to start after a restart.
// Does nothing when it is already recorded, to avoid needless flash writes.
static esp_err_t record_boot_slot(const esp_partition_t *slot)
{
    if (esp_ota_get_boot_partition() == slot) {
        return ESP_OK;
    }
    // Checks that the slot holds a valid firmware image before recording it.
    return esp_ota_set_boot_partition(slot);
}

static void record_self_as_boot_slot(void)
{
    esp_err_t err = record_boot_slot(esp_ota_get_running_partition());
    if (err != ESP_OK) {
        printf("Could not record this firmware as boot slot: %s\n", esp_err_to_name(err));
    }
}

static void hand_over_to_meshcore(void)
{
    const esp_partition_t *meshcore = find_slot(ESP_PARTITION_SUBTYPE_APP_OTA_0);
    if (meshcore == NULL) {
        printf("Cannot hand over: slot app0 not found.\n");
        return;
    }
    if (meshcore == esp_ota_get_running_partition()) {
        printf("Cannot hand over: this firmware is running from app0.\n");
        return;
    }

    esp_err_t err = record_boot_slot(meshcore);
    if (err != ESP_OK) {
        printf("Cannot hand over: %s\n", esp_err_to_name(err));
        return;
    }

    printf("MeshCore recorded. Restarting...\n");
    fflush(stdout);
    vTaskDelay(pdMS_TO_TICKS(200));
    esp_restart();
}

// --- Start-up of the hardware ----------------------------------------------

static void start_keyboard(void)
{
    esp_err_t err = m9_keyboard_open_bus();
    if (err != ESP_OK) {
        printf("Keyboard: could not open the I2C bus: %s\n", esp_err_to_name(err));
        return;
    }

    if (m9_keyboard_find() == ESP_OK) {
        printf("Keyboard: found at I2C address 0x%02X.\n", m9_keyboard_address());
    } else {
        printf("Keyboard: no controller answered on address 0x%02X or 0x%02X.\n",
               M9_KEYBOARD_ADDR_HW_1_1, M9_KEYBOARD_ADDR_HW_1_0);
    }
}

static void start_screen(void)
{
    esp_err_t err = m9_display_init();
    if (err == ESP_OK) {
        err = m9_textscreen_init();
    }
    if (err != ESP_OK) {
        printf("Display: could not start: %s\n", esp_err_to_name(err));
        return;
    }
    s_screen_ready = true;
}

// --- SD card test ----------------------------------------------------------

// Lists the root folder on the serial port and returns the number of entries,
// or -1 when the folder cannot be opened.
static int list_sdcard_root(void)
{
    DIR *folder = opendir(M9_SDCARD_MOUNT_POINT);
    if (folder == NULL) {
        return -1;
    }

    int count = 0;
    struct dirent *entry;
    while ((entry = readdir(folder)) != NULL) {
        if (count < MAX_LISTED_ENTRIES) {
            printf("  %s%s\n", entry->d_name, entry->d_type == DT_DIR ? "/" : "");
        }
        count++;
    }
    closedir(folder);

    if (count > MAX_LISTED_ENTRIES) {
        printf("  ... and %d more\n", count - MAX_LISTED_ENTRIES);
    }
    return count;
}

// Writes a small file in the PLUGH folder, reads it back, compares and
// removes it again. Returns true when every step succeeded.
static bool sdcard_write_and_read_back(void)
{
    if (mkdir(PLUGH_FOLDER, 0775) != 0 && errno != EEXIST) {
        printf("SD card: could not create %s: %s\n", PLUGH_FOLDER, strerror(errno));
        return false;
    }

    FILE *file = fopen(SELFTEST_FILE, "w");
    if (file == NULL) {
        printf("SD card: could not create %s: %s\n", SELFTEST_FILE, strerror(errno));
        return false;
    }
    bool written = fputs(SELFTEST_TEXT, file) >= 0;
    written = (fclose(file) == 0) && written;
    if (!written) {
        printf("SD card: could not write %s\n", SELFTEST_FILE);
        return false;
    }

    char read_back[sizeof(SELFTEST_TEXT) + 8] = {0};
    file = fopen(SELFTEST_FILE, "r");
    if (file == NULL) {
        printf("SD card: could not reopen %s: %s\n", SELFTEST_FILE, strerror(errno));
        return false;
    }
    size_t length = fread(read_back, 1, sizeof(read_back) - 1, file);
    fclose(file);
    read_back[length] = '\0';

    bool identical = strcmp(read_back, SELFTEST_TEXT) == 0;
    if (!identical) {
        printf("SD card: read back \"%s\", expected \"%s\"\n", read_back, SELFTEST_TEXT);
    }

    if (unlink(SELFTEST_FILE) != 0) {
        printf("SD card: could not remove %s: %s\n", SELFTEST_FILE, strerror(errno));
        return false;
    }
    return identical;
}

static void test_sdcard(void)
{
    // Room for the longest report line; the display wraps lines that are
    // wider than the screen.
    char line[80];

    esp_err_t err = m9_sdcard_mount();
    if (err != ESP_OK) {
        snprintf(line, sizeof(line), "SD card: not mounted (%s)", esp_err_to_name(err));
        report(line);
        return;
    }

    unsigned megabytes = (unsigned)(m9_sdcard_capacity_bytes() / (1024 * 1024));
    snprintf(line, sizeof(line), "SD card: mounted, %u MB", megabytes);
    report(line);

    printf("SD card: root folder:\n");
    int entries = list_sdcard_root();
    if (entries < 0) {
        report("SD card: cannot list the root folder");
    } else {
        snprintf(line, sizeof(line), "SD card: %d items in the root folder", entries);
        report(line);
    }

    report(sdcard_write_and_read_back() ? "SD card: write and read back OK"
                                        : "SD card: write test FAILED");
}

// --- Memory ----------------------------------------------------------------

// Reports the working memory: the chip's own RAM and the extra 8 MB (PSRAM).
static void report_memory(void)
{
    char line[80];

    unsigned internal_kb = (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024);
    unsigned extra_kb = (unsigned)(heap_caps_get_total_size(MALLOC_CAP_SPIRAM) / 1024);

    snprintf(line, sizeof(line), "Memory: %u KB free on the chip", internal_kb);
    report(line);
    if (extra_kb > 0) {
        snprintf(line, sizeof(line), "Memory: %u KB extra (PSRAM)", extra_kb);
        report(line);
    } else {
        report("Memory: extra memory NOT available");
    }
}

// --- Input -----------------------------------------------------------------

// Shows a typed key on the display.
static void show_key_on_screen(uint8_t code)
{
    if (!s_screen_ready) {
        return;
    }

    if (code == M9_KEY_ENTER) {
        m9_textscreen_put_char('\n');
    } else if (code == M9_KEY_BACKSPACE || code == M9_KEY_BACKSPACE_LONG) {
        m9_textscreen_put_char('\b');
    } else if (code >= 0x20 && code <= 0x7E) {
        m9_textscreen_put_char((char)code);
    } else {
        return;   // keys without a character leave the screen as it is
    }
    m9_textscreen_flush();
}

static void handle_serial_command(uint8_t key)
{
    if (key == 's' || key == 'S') {
        print_status();
    } else if (key == 'm' || key == 'M') {
        hand_over_to_meshcore();
    }
}

static void handle_keyboard_key(uint8_t code)
{
    print_key(code);
    if (code == M9_KEY_CHAT) {
        hand_over_to_meshcore();
        return;
    }
    show_key_on_screen(code);
}

void app_main(void)
{
    ESP_ERROR_CHECK(uart_driver_install(CONSOLE_UART, CONSOLE_RX_BUFFER, 0, 0, NULL, 0));

    printf("\nPLUGH started\n");
    record_self_as_boot_slot();

    esp_err_t err = m9_board_init();
    if (err != ESP_OK) {
        printf("Board: could not start the shared hardware: %s\n", esp_err_to_name(err));
    }

    start_keyboard();
    start_screen();

    report("PLUGH");
    report("");
    test_sdcard();
    report_memory();
    report("");
    report("Type on the keyboard.");
    report("Chat key: start MeshCore.");
    report("");
    print_status();

    TickType_t last_heartbeat = xTaskGetTickCount();
    while (true) {
        // Waiting for a serial byte doubles as the poll interval.
        uint8_t serial_key;
        if (uart_read_bytes(CONSOLE_UART, &serial_key, 1, pdMS_TO_TICKS(POLL_INTERVAL_MS)) == 1) {
            handle_serial_command(serial_key);
        }

        uint8_t key_code;
        if (m9_keyboard_read_key(&key_code)) {
            handle_keyboard_key(key_code);
        }

        if (xTaskGetTickCount() - last_heartbeat >= pdMS_TO_TICKS(HEARTBEAT_INTERVAL_MS)) {
            last_heartbeat = xTaskGetTickCount();
            printf("PLUGH alive (type on the M9; Chat key = MeshCore)\n");
        }
    }
}

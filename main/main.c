// SPDX-License-Identifier: GPL-3.0-or-later
//
// PLUGH: interactive fiction for the Elecrow ThinkNode M9, next to MeshCore.
//
// This firmware lives in the second firmware slot (app1).
//
//   - At start it records itself (app1) in otadata, so that a software
//     restart of this firmware comes back here.
//   - It copies the built-in story, Adventure, to the SD card when it is not
//     there yet, and plays it with the Bocfel interpreter.
//   - The state of the story is saved every time it waits for input. After
//     switching off, or a visit to MeshCore, play continues where it stopped.
//   - The Chat key hands over to MeshCore (app0), which then runs until the
//     device is switched off and on again.
//
// The USB serial port (115200 baud) mirrors the display, and text typed
// there counts as keyboard input.

#include <errno.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "driver/uart.h"
#include "esp_err.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_partition.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "bocfel_run.h"
#include "m9_board.h"
#include "m9_console.h"
#include "m9_display.h"
#include "m9_keyboard.h"
#include "m9_sdcard.h"
#include "m9_textscreen.h"

#define SERIAL_UART             UART_NUM_0
#define SERIAL_RX_BUFFER        256

// Folders on the SD card that belong to this firmware.
#define PLUGH_FOLDER            M9_SDCARD_MOUNT_POINT "/plugh"
#define GAMES_FOLDER            PLUGH_FOLDER "/games"
#define SAVES_FOLDER            PLUGH_FOLDER "/saves"

// The story that is built into the firmware.
#define BUILTIN_STORY_PATH      GAMES_FOLDER "/Advent.z5"
extern const uint8_t builtin_story_start[] asm("_binary_Advent_z5_start");
extern const uint8_t builtin_story_end[]   asm("_binary_Advent_z5_end");

// Where the interpreter keeps the state of the built-in story between
// sessions, so that play continues where it stopped.
#define BUILTIN_AUTOSAVE_PATH   SAVES_FOLDER "/Advent.z5.autosave"

// The interpreter runs in its own task, with a stack sized for it.
#define STORY_TASK_STACK_BYTES  (64 * 1024)
#define STORY_TASK_PRIORITY     5

#define RESTART_DELAY_MS        3000

// Longest diagnostic line that is passed on whole; longer ones are cut.
#define LOG_LINE_BYTES          256

// True once the display shows the text screen.
static bool s_screen_ready;

// --- Reporting -------------------------------------------------------------

// Sends the diagnostic messages of ESP-IDF to the serial port.
//
// By default they go to the standard output of the task that causes them.
// For the story task that is the display, where they would end up in the
// middle of the story.
static int log_to_serial(const char *format, va_list arguments)
{
    char line[LOG_LINE_BYTES];

    int length = vsnprintf(line, sizeof(line), format, arguments);
    if (length <= 0) {
        return length;
    }
    if (length >= (int)sizeof(line)) {
        length = sizeof(line) - 1;
    }
    uart_write_bytes(SERIAL_UART, line, (size_t)length);
    return length;
}

// Prints one line on the serial port and, when available, on the display.
// For use before the story starts.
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

static void print_slot(const char *role, const esp_partition_t *slot)
{
    if (slot == NULL) {
        printf("  %-9s (not found)\n", role);
        return;
    }
    printf("  %-9s %s at 0x%06x\n", role, slot->label, (unsigned)slot->address);
}

// Prints the state of the firmware on the serial port.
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
    printf("  memory    %u KB free on the chip, %u KB extra (PSRAM)\n",
           (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024),
           (unsigned)(heap_caps_get_total_size(MALLOC_CAP_SPIRAM) / 1024));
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

// Restarts into MeshCore. Returns only when that is not possible.
static void hand_over_to_meshcore(void)
{
    const esp_partition_t *meshcore = find_slot(ESP_PARTITION_SUBTYPE_APP_OTA_0);
    if (meshcore == NULL || meshcore == esp_ota_get_running_partition()) {
        return;
    }
    if (record_boot_slot(meshcore) != ESP_OK) {
        return;
    }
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

// --- The built-in story ----------------------------------------------------

static bool make_folder(const char *path)
{
    if (mkdir(path, 0775) == 0 || errno == EEXIST) {
        return true;
    }
    printf("Could not create %s: %s\n", path, strerror(errno));
    return false;
}

// True when the story on the SD card has the size of the built-in one.
static bool builtin_story_is_on_card(size_t expected_size)
{
    struct stat info;
    return stat(BUILTIN_STORY_PATH, &info) == 0 && (size_t)info.st_size == expected_size;
}

// Makes sure the built-in story is on the SD card. Returns true on success.
static bool install_builtin_story(void)
{
    size_t size = (size_t)(builtin_story_end - builtin_story_start);

    if (!make_folder(PLUGH_FOLDER) || !make_folder(GAMES_FOLDER) || !make_folder(SAVES_FOLDER)) {
        return false;
    }
    if (builtin_story_is_on_card(size)) {
        return true;
    }

    FILE *file = fopen(BUILTIN_STORY_PATH, "wb");
    if (file == NULL) {
        printf("Could not create %s: %s\n", BUILTIN_STORY_PATH, strerror(errno));
        return false;
    }
    bool written = fwrite(builtin_story_start, 1, size, file) == size;
    written = (fclose(file) == 0) && written;
    if (!written) {
        printf("Could not write %s\n", BUILTIN_STORY_PATH);
    }
    return written;
}

// --- Playing ---------------------------------------------------------------

// Keys the console does not use itself arrive here.
static void handle_special_key(uint8_t code)
{
    if (code == M9_KEY_CHAT) {
        hand_over_to_meshcore();
    }
}

// The task the interpreter runs in. When the story ends, the firmware
// restarts: the interpreter cannot be started twice.
static void story_task(void *unused)
{
    (void)unused;

    if (m9_console_attach_to_this_task() != ESP_OK) {
        report("Could not start the console.");
        vTaskDelete(NULL);
        return;
    }

    // When an earlier session was saved, the interpreter replays its recent
    // text before it asks for input. Only the last screenful matters then.
    struct stat autosave_info;
    if (stat(BUILTIN_AUTOSAVE_PATH, &autosave_info) == 0) {
        m9_console_fast_forward_until_input();
    }

    // From here on, the standard output of this task is the M9 console.
    bocfel_run(BUILTIN_STORY_PATH, BUILTIN_AUTOSAVE_PATH);

    printf("\n[The story has ended. Restarting.]\n");
    fflush(stdout);
    vTaskDelay(pdMS_TO_TICKS(RESTART_DELAY_MS));
    esp_restart();
}

void app_main(void)
{
    ESP_ERROR_CHECK(uart_driver_install(SERIAL_UART, SERIAL_RX_BUFFER, 0, 0, NULL, 0));
    esp_log_set_vprintf(log_to_serial);

    printf("\nPLUGH started\n");
    record_self_as_boot_slot();

    esp_err_t err = m9_board_init();
    if (err != ESP_OK) {
        printf("Board: could not start the shared hardware: %s\n", esp_err_to_name(err));
    }

    start_keyboard();
    start_screen();

    err = m9_sdcard_mount();
    print_status();

    if (err != ESP_OK) {
        report("PLUGH");
        report("");
        report("The SD card could not be read.");
        report("Stories live on the SD card,");
        report("so there is nothing to play.");
        return;
    }
    if (!install_builtin_story()) {
        report("PLUGH");
        report("");
        report("Could not put the built-in story");
        report("on the SD card.");
        return;
    }

    m9_console_set_key_handler(handle_special_key);

    BaseType_t created = xTaskCreate(story_task, "story", STORY_TASK_STACK_BYTES,
                                     NULL, STORY_TASK_PRIORITY, NULL);
    if (created != pdPASS) {
        report("Could not start the story (out of memory).");
    }
}

// SPDX-License-Identifier: GPL-3.0-or-later
//
// PLUGH: interactive fiction for the Elecrow ThinkNode M9, next to MeshCore.
//
// This firmware lives in the second firmware slot (app1).
//
//   - At start it records itself (app1) in otadata, so that a software
//     restart of this firmware comes back here.
//   - The library lists the stories on the SD card; the Bocfel interpreter
//     plays the chosen one. The firmware comes without stories: the player
//     adds them from a browser, through the transfer page.
//   - The state of a story is saved every time it waits for input. After
//     switching off, or a visit to MeshCore, play continues where it stopped.
//   - The Home key leaves the story for the library.
//   - The Menu key (the speech balloon with lines) opens the menu of the
//     story: the size of its text, and the way to the library.
//   - The Chat key hands over to MeshCore (app0), which then runs until the
//     device is switched off and on again.
//
// Text typed on the USB serial port (115200 baud) counts as keyboard input.
// Diagnostic messages are printed there.

#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "driver/uart.h"
#include "esp_err.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_partition.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "curses.h"
#include "m9_board.h"
#include "m9_display.h"
#include "m9_input.h"
#include "m9_keyboard.h"
#include "m9_sdcard.h"
#include "m9_textscreen.h"
#include "session.h"
#include "settings.h"
#include "stories.h"

#define SERIAL_UART             UART_NUM_0
#define SERIAL_RX_BUFFER        256

// The library and the interpreter run in their own task, with a stack
// sized for the interpreter.
#define STORY_TASK_STACK_BYTES  (64 * 1024)
#define STORY_TASK_PRIORITY     5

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

// The reason the processor started, in words, for the status report.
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

// Prints one line of the status report about a firmware slot.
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
    printf("  memory    %u KB free on the chip (largest piece %u KB), %u KB extra (PSRAM)\n",
           (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024),
           (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) / 1024),
           (unsigned)(heap_caps_get_total_size(MALLOC_CAP_SPIRAM) / 1024));
    printf("  M9 keyboard: Chat key = hand over to MeshCore\n\n");
}

// --- Dual boot -------------------------------------------------------------

// The firmware slot of this kind (app0 or app1), or NULL when there is none.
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

// Records the slot this firmware runs from as the one to start after a
// restart, so that a restart of PLUGH comes back to PLUGH and not to
// MeshCore.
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

// Opens the keyboard and reports where it was found. PLUGH goes on without it.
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

// Starts the display and the text screen. PLUGH goes on without them.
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

// --- Playing ---------------------------------------------------------------

// Keys the text screen does not use for typing arrive here.
static void handle_special_key(uint8_t code)
{
    if (code == M9_KEY_CHAT) {
        hand_over_to_meshcore();
        return;
    }

    // The other keys with a function only arrive here while a story is
    // being played; the screens of PLUGH handle them themselves. The state
    // of the story was saved when it started waiting for a key, so leaving
    // loses nothing. The restart ends in the library.
    bool leave = false;
    if (code == M9_KEY_HOME && session_is_playing()) {
        leave = true;
    } else if (code == M9_KEY_MESSAGE && session_is_playing()) {
        leave = session_show_story_menu();
    } else {
        // Shows the code of a key in the serial monitor, which is how the
        // codes of the keys of the M9 are found.
        printf("Key 0x%02X has no function here.\n", code);
    }

    if (leave) {
        session_leave_story();
        esp_restart();
    }
}

// The task the library and the interpreter run in.
static void story_task(void *unused)
{
    (void)unused;

    session_run();

    // The interpreter cannot be started twice: restart to play again.
    printf("The story has ended. Restarting.\n");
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
    if (!stories_prepare()) {
        report("PLUGH");
        report("");
        report("The SD card could not be written.");
        report("Stories and saved games live there.");
        return;
    }

    // From here on the screen is used through curses, in the colours and
    // at the size of text the player chose.
    m9_textscreen_set_theme(settings_theme());
    m9_textscreen_set_size(settings_text_size());
    initscr();

    m9_input_set_special_key_handler(handle_special_key);

    BaseType_t created = xTaskCreate(story_task, "story", STORY_TASK_STACK_BYTES,
                                     NULL, STORY_TASK_PRIORITY, NULL);
    if (created != pdPASS) {
        report("Could not start the story (out of memory).");
    }
}

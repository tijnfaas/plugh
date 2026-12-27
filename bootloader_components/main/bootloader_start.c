/*
 * SPDX-FileCopyrightText: 2015-2021 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Based on the ESP-IDF v5.5.7 example custom_bootloader/bootloader_override.
 * Changed for the ThinkNode M9 dual-boot project: the slot selection rule in
 * select_partition_number().
 *
 * Selection rule
 * --------------
 * - After power-on (or a press of the reset button) the device always starts
 *   the default slot, app1.
 * - After any other reset (software restart, wake from deep sleep, watchdog)
 *   the device starts the slot recorded in otadata, as a stock bootloader does.
 *
 * The firmware in app1 records "app0" in otadata to hand over to MeshCore.
 * MeshCore then keeps running across its own restarts. Switching the device
 * off and on brings it back to app1.
 *
 * This bootloader never writes to flash.
 */
#include <stdbool.h>
#include <sys/reent.h>
#include "sdkconfig.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "soc/reset_reasons.h"
#include "bootloader_init.h"
#include "bootloader_utility.h"
#include "bootloader_common.h"

/* Index of the slot started after power-on: 1 = app1 (ota_1). */
#define DEFAULT_SLOT_INDEX  1

static const char* TAG = "boot";

static int select_partition_number(bootloader_state_t *bs);

/*
 * We arrive here after the ROM bootloader finished loading this second stage bootloader from flash.
 * The hardware is mostly uninitialized, flash cache is down and the app CPU is in reset.
 * We do have a stack, so we can do the initialization in C.
 */
void __attribute__((noreturn)) call_start_cpu0(void)
{
    // 1. Hardware initialization
    if (bootloader_init() != ESP_OK) {
        bootloader_reset();
    }

#ifdef CONFIG_BOOTLOADER_SKIP_VALIDATE_IN_DEEP_SLEEP
    // If this boot is a wake up from the deep sleep then go to the short way,
    // try to load the application which worked before deep sleep.
    // It skips a lot of checks due to it was done before (while first boot).
    bootloader_utility_load_boot_image_from_deep_sleep();
    // If it is not successful try to load an application as usual.
#endif

    // 2. Select the number of boot partition
    bootloader_state_t bs = {0};
    int boot_index = select_partition_number(&bs);
    if (boot_index == INVALID_INDEX) {
        bootloader_reset();
    }

    // 3. Load the app image for booting.
    //    If the selected slot holds no valid image, the other slots are tried.
    bootloader_utility_load_boot_image(&bs, boot_index);
}

static bool started_by_power_on(void)
{
    return esp_rom_get_reset_reason(0) == RESET_REASON_CHIP_POWER_ON;
}

// Select the number of boot partition
static int select_partition_number(bootloader_state_t *bs)
{
    // 1. Load partition table
    if (!bootloader_utility_load_partition_table(bs)) {
        ESP_LOGE(TAG, "load partition table error!");
        return INVALID_INDEX;
    }

    // 2. After power-on: always the default slot, if the table has one.
    if (started_by_power_on() && bs->app_count > DEFAULT_SLOT_INDEX) {
        ESP_LOGI(TAG, "M9 dual boot: power-on, starting default slot %d", DEFAULT_SLOT_INDEX);
        return DEFAULT_SLOT_INDEX;
    }

    // 3. Any other reset: the slot recorded in otadata.
    int recorded_index = bootloader_utility_get_selected_boot_partition(bs);
    ESP_LOGI(TAG, "M9 dual boot: restart, starting recorded slot %d", recorded_index);
    return recorded_index;
}

#if CONFIG_LIBC_NEWLIB
// Return global reent struct if any newlib functions are linked to bootloader
struct _reent *__getreent(void)
{
    return _GLOBAL_REENT;
}
#endif

// SPDX-License-Identifier: GPL-3.0-or-later
//
// The SD card built into the M9, as the folder /sdcard.
//
// The card is soldered inside the device and shares its SPI bus with the
// display. ESP-IDF's "SD over SPI" driver and its FAT file system do the
// work; after m9_sdcard_mount() the ordinary C functions (fopen, opendir,
// rename) work on paths below /sdcard.
//
// The card is never formatted here. It may hold the files of other firmware,
// MeshCore among them, and a card that cannot be read is a reason to stop,
// not to wipe it.

#include "m9_sdcard.h"

#include "driver/sdspi_host.h"
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"

#include "m9_board.h"

// Files that can be open at the same time. PLUGH has at most a story, a
// save file and an upload open; each open file costs memory.
#define MAX_OPEN_FILES          4

// Only used when a card is formatted, which this driver never does; the
// mount configuration needs a value all the same.
#define ALLOCATION_UNIT_BYTES   (16 * 1024)

// The card, once it is mounted; NULL before that.
static sdmmc_card_t *s_card;

esp_err_t m9_sdcard_mount(void)
{
    if (s_card != NULL) {
        return ESP_OK;
    }

    esp_err_t err = m9_board_init();
    if (err != ESP_OK) {
        return err;
    }

    // The card is reached over the SPI bus that m9_board_init() started,
    // not over a bus of its own.
    sdmmc_host_t host = SDSPI_HOST_DEFAULT();
    host.slot = M9_SPI_HOST;

    sdspi_device_config_t device = SDSPI_DEVICE_CONFIG_DEFAULT();
    device.gpio_cs = M9_SDCARD_CS_GPIO;
    device.host_id = M9_SPI_HOST;

    const esp_vfs_fat_sdmmc_mount_config_t mount = {
        // Never format: see the note at the top of this file.
        .format_if_mount_failed = false,
        .max_files = MAX_OPEN_FILES,
        .allocation_unit_size = ALLOCATION_UNIT_BYTES,
    };

    sdmmc_card_t *card = NULL;
    err = esp_vfs_fat_sdspi_mount(M9_SDCARD_MOUNT_POINT, &host, &device, &mount, &card);
    if (err != ESP_OK) {
        return err;
    }

    s_card = card;
    return ESP_OK;
}

bool m9_sdcard_is_mounted(void)
{
    return s_card != NULL;
}

uint64_t m9_sdcard_capacity_bytes(void)
{
    if (s_card == NULL) {
        return 0;
    }
    return (uint64_t)s_card->csd.capacity * (uint64_t)s_card->csd.sector_size;
}

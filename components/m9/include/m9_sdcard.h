// SPDX-License-Identifier: GPL-3.0-or-later
//
// The built-in SD card of the ThinkNode M9, mounted as a FAT file system.
// Once mounted, files are reached with the standard C functions (fopen,
// opendir, ...) under M9_SDCARD_MOUNT_POINT.

#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

#define M9_SDCARD_MOUNT_POINT   "/sdcard"

// Mounts the card. Never formats it: a card that cannot be read is left
// untouched and an error is returned.
esp_err_t m9_sdcard_mount(void);

bool m9_sdcard_is_mounted(void);

// Size of the card in bytes, or 0 when it is not mounted.
uint64_t m9_sdcard_capacity_bytes(void);

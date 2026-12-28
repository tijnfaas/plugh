// SPDX-License-Identifier: GPL-3.0-or-later
//
// Reads key codes from the keyboard controller of the ThinkNode M9.
//
// The controller scans the key matrix itself and hands out one key code per
// read. Printable keys arrive as their ASCII value; the other keys use the
// codes below. The controller applies Shift and Sym itself.

#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

#define M9_KEY_BACKSPACE        0x08
#define M9_KEY_ENTER            0x0D
#define M9_KEY_CHAT             0x81
#define M9_KEY_HOME             0x82
#define M9_KEY_MESSAGE          0x83   // speech balloon with lines
#define M9_KEY_LOCATION         0x84   // location pin
#define M9_KEY_MAP              0x85
#define M9_KEY_BACK             0x86   // bent arrow
#define M9_KEY_BACKSPACE_LONG   0x89
#define M9_KEY_LEFT             0xB4
#define M9_KEY_UP               0xB5
#define M9_KEY_DOWN             0xB6
#define M9_KEY_RIGHT            0xB7

// Opens the I2C bus the keyboard controller is on. Call once.
esp_err_t m9_keyboard_open_bus(void);

// Looks for the controller on both known addresses.
// Returns ESP_OK when found, ESP_ERR_NOT_FOUND when nothing answers.
esp_err_t m9_keyboard_find(void);

// I2C address of the controller that was found, or 0 when none was found.
uint8_t m9_keyboard_address(void);

// Fetches the next key code. Returns true and fills `code` when a key was
// pressed since the previous call; returns false when there is nothing new.
bool m9_keyboard_read_key(uint8_t *code);

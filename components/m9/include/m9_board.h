// SPDX-License-Identifier: GPL-3.0-or-later
//
// Pin assignments and shared hardware of the Elecrow ThinkNode M9.
// Source: the device tree of the Tactility project for this board
// (Devices/elecrow-thinknode-m9), cross-checked against the Elecrow wiki.

#pragma once

#include "driver/spi_common.h"
#include "esp_err.h"

// Keyboard controller: its own I2C bus, separate from the sensor bus.
#define M9_KEYBOARD_I2C_PORT        1
#define M9_KEYBOARD_SDA_GPIO        20
#define M9_KEYBOARD_SCL_GPIO        21
#define M9_KEYBOARD_I2C_HZ          100000

// The controller answers on a different address per hardware version.
#define M9_KEYBOARD_ADDR_HW_1_0     0x6C
#define M9_KEYBOARD_ADDR_HW_1_1     0x6D

// Power rail for display, SD card, radio and sensors. Low switches it on.
#define M9_PERIPHERAL_POWER_GPIO    18

// SPI bus shared by the display, the SD card and the LoRa radio.
#define M9_SPI_HOST                 SPI2_HOST
#define M9_SPI_SCLK_GPIO            40
#define M9_SPI_MOSI_GPIO            47
#define M9_SPI_MISO_GPIO            38

// Largest block sent over the shared bus in one go: one text row of the
// display, 320 pixels wide and 16 pixel lines high, 2 bytes per pixel.
#define M9_SPI_MAX_TRANSFER_BYTES   (320 * 16 * 2)

// Chip-select lines on the shared bus. A device listens while its line is low.
#define M9_DISPLAY_CS_GPIO          16
#define M9_SDCARD_CS_GPIO           48
#define M9_LORA_CS_GPIO             39

// Display: ST7789 controller, 240x320 panel mounted in landscape.
#define M9_DISPLAY_DC_GPIO          15
#define M9_DISPLAY_RESET_GPIO       14
#define M9_DISPLAY_BACKLIGHT_GPIO   17   // low switches the backlight on

// Prepares the hardware that the display and the SD card share:
//   - drives all chip-select lines high, so no device listens by accident
//   - switches the peripheral power rail on
//   - starts the shared SPI bus
// Safe to call more than once; later calls do nothing.
esp_err_t m9_board_init(void);

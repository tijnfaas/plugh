// SPDX-License-Identifier: GPL-3.0-or-later
//
// The hardware that the display and the SD card share, and the order in which
// it has to be switched on.
//
// The display, the SD card and the LoRa radio sit on one SPI bus and get their
// power from one rail. Three things can go wrong when that is started
// carelessly, and m9_board_init() prevents each of them:
//
//   - A device whose chip-select line floats may take bus traffic for another
//     device as meant for itself. So all three lines are driven high (not
//     selected) first, the radio's too, although PLUGH never talks to it.
//   - The devices need a moment after the rail comes up before they answer.
//   - The bus must exist before the display or the card driver attaches to it.
//
// See include/m9_board.h for the pins.

#include "m9_board.h"

#include <stdbool.h>
#include <stddef.h>

#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

// How long the devices on the power rail get to start up before they are
// addressed. The display and the card answer well within this time.
#define POWER_SETTLE_MS     100

// True once m9_board_init() has succeeded; later calls then do nothing.
static bool s_ready;

// Makes `gpio` an output and drives it to `level`.
static esp_err_t drive_output(int gpio, int level)
{
    const gpio_config_t config = {
        .pin_bit_mask = 1ULL << gpio,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };

    // Set the level first, so the pin never drives the wrong level.
    esp_err_t err = gpio_set_level(gpio, level);
    if (err != ESP_OK) {
        return err;
    }
    return gpio_config(&config);
}

// Drives the chip-select line of every device on the shared bus high, so
// that none of them listens. This includes the LoRa radio, which PLUGH does
// not use: left floating, it could answer on the bus and garble the traffic
// of the display and the card.
static esp_err_t release_all_chip_selects(void)
{
    static const int chip_selects[] = {
        M9_DISPLAY_CS_GPIO,
        M9_SDCARD_CS_GPIO,
        M9_LORA_CS_GPIO,
    };

    for (size_t i = 0; i < sizeof(chip_selects) / sizeof(chip_selects[0]); i++) {
        esp_err_t err = drive_output(chip_selects[i], 1);
        if (err != ESP_OK) {
            return err;
        }
    }
    return ESP_OK;
}

// Starts the SPI bus the devices share. The quad-SPI pins are not connected
// (-1). The largest transfer is one text row of the display; ESP-IDF sizes
// its buffers for it.
static esp_err_t start_spi_bus(void)
{
    const spi_bus_config_t config = {
        .sclk_io_num = M9_SPI_SCLK_GPIO,
        .mosi_io_num = M9_SPI_MOSI_GPIO,
        .miso_io_num = M9_SPI_MISO_GPIO,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = M9_SPI_MAX_TRANSFER_BYTES,
    };
    return spi_bus_initialize(M9_SPI_HOST, &config, SPI_DMA_CH_AUTO);
}

esp_err_t m9_board_init(void)
{
    if (s_ready) {
        return ESP_OK;
    }

    esp_err_t err = release_all_chip_selects();
    if (err != ESP_OK) {
        return err;
    }

    // Low switches the rail on. Only after the chip selects are high: a
    // device that powers up selected would start listening at once.
    err = drive_output(M9_PERIPHERAL_POWER_GPIO, 0);
    if (err != ESP_OK) {
        return err;
    }
    vTaskDelay(pdMS_TO_TICKS(POWER_SETTLE_MS));

    err = start_spi_bus();
    if (err != ESP_OK) {
        return err;
    }

    s_ready = true;
    return ESP_OK;
}

// SPDX-License-Identifier: GPL-3.0-or-later
//
// The keyboard of the M9.
//
// The keys are read by a small controller of their own, which PLUGH reaches
// over an I2C bus that only the keyboard is on. The controller remembers one
// key press; reading it hands the key over and empties it.
//
// Protocol (as used by the Tactility driver for this board):
//   read one byte from register 0x01
//     0x00  no key since the previous read
//     0xFF  invalid, ignore
//     other the key code (see include/m9_keyboard.h)
//
// There is no interrupt line: the keyboard is asked regularly whether there
// is a key (see m9_curses.c).
//
// This driver only reads. It never writes settings to the controller, and it
// never writes firmware to it: the controller is shared with MeshCore and
// there is no way to restore it from here.

#include "m9_keyboard.h"

#include <stdio.h>

#include "driver/i2c_master.h"
#include "m9_board.h"

// The register of the controller that holds the last key press, and the
// two values it can hold that are not a key.
#define KEY_REGISTER        0x01
#define KEY_NONE            0x00
#define KEY_INVALID         0xFF

// How long to wait for the controller to answer. It answers within a few
// milliseconds; a longer wait would freeze the screen when it is absent.
#define I2C_TIMEOUT_MS      50

static i2c_master_bus_handle_t s_bus;        // NULL until the bus is open
static i2c_master_dev_handle_t s_device;    // NULL until the controller is found
static uint8_t s_address;                   // where the controller answered

// True after a failed read was reported, until a read succeeds again.
static bool s_read_error_reported;

esp_err_t m9_keyboard_open_bus(void)
{
    if (s_bus != NULL) {
        return ESP_OK;
    }

    // GPIO20 doubles as a USB data pin on the ESP32-S3. Selecting it for I2C
    // disconnects the chip's internal USB function from the pin; the M9 does
    // its USB communication through a separate serial chip, so nothing is lost.
    const i2c_master_bus_config_t config = {
        .i2c_port = M9_KEYBOARD_I2C_PORT,
        .sda_io_num = M9_KEYBOARD_SDA_GPIO,
        .scl_io_num = M9_KEYBOARD_SCL_GPIO,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    return i2c_new_master_bus(&config, &s_bus);
}

// Registers the controller at `address` with the I2C driver, so that it can
// be read.
static esp_err_t attach(uint8_t address)
{
    const i2c_device_config_t config = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = address,
        .scl_speed_hz = M9_KEYBOARD_I2C_HZ,
    };

    esp_err_t err = i2c_master_bus_add_device(s_bus, &config, &s_device);
    if (err == ESP_OK) {
        s_address = address;
    }
    return err;
}

esp_err_t m9_keyboard_find(void)
{
    if (s_bus == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    if (s_device != NULL) {
        return ESP_OK;
    }

    // The address differs per hardware version of the M9. Try the newer
    // version first; asking an address where nothing lives is harmless.
    static const uint8_t candidates[] = {
        M9_KEYBOARD_ADDR_HW_1_1,
        M9_KEYBOARD_ADDR_HW_1_0,
    };

    for (size_t i = 0; i < sizeof(candidates); i++) {
        if (i2c_master_probe(s_bus, candidates[i], I2C_TIMEOUT_MS) == ESP_OK) {
            return attach(candidates[i]);
        }
    }
    return ESP_ERR_NOT_FOUND;
}

uint8_t m9_keyboard_address(void)
{
    return s_address;
}

bool m9_keyboard_read_key(uint8_t *code)
{
    if (s_device == NULL || code == NULL) {
        return false;
    }

    // One transaction: name the register, then read its one byte.
    const uint8_t reg = KEY_REGISTER;
    uint8_t value = KEY_NONE;
    esp_err_t err = i2c_master_transmit_receive(s_device, &reg, 1, &value, 1, I2C_TIMEOUT_MS);

    if (err != ESP_OK) {
        // Report the first failure only, so a broken bus does not flood the log.
        if (!s_read_error_reported) {
            s_read_error_reported = true;
            printf("Keyboard read failed: %s\n", esp_err_to_name(err));
        }
        return false;
    }
    s_read_error_reported = false;

    if (value == KEY_NONE || value == KEY_INVALID) {
        return false;
    }
    *code = value;
    return true;
}

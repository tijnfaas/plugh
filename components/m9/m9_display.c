// SPDX-License-Identifier: GPL-3.0-or-later
//
// The display of the M9: a 240x320 ST7789 panel, used in landscape as 320x240.
//
// ESP-IDF's esp_lcd component drives the panel over the shared SPI bus. This
// file adds what is particular to the M9: the pins, the orientation, the
// inverted colours of this panel, and the backlight.
//
// Pixels are sent in blocks. esp_lcd sends a block in the background and
// reports through an interrupt when it is out. m9_display_draw() waits for
// that report, so that its caller can fill the same buffer again as soon as
// the call returns. A buffer must come from m9_display_alloc_pixels(): the
// SPI hardware reads it directly (DMA), which only works for memory on the
// chip itself, not for the extra memory (PSRAM).

#include "m9_display.h"

#include <stdbool.h>

#include "driver/gpio.h"
#include "esp_heap_caps.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_vendor.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#include "m9_board.h"

// Speed of the SPI bus while talking to the display. The panel takes 40 MHz
// over the short traces of the M9; a full screen then takes about 30 ms.
#define DISPLAY_SPI_HZ          (40 * 1000 * 1000)

// The panel, once it is initialised; NULL before that.
static esp_lcd_panel_handle_t s_panel;

// Given by the interrupt when a block of pixels is out, taken by
// m9_display_draw(), which waits for it.
static SemaphoreHandle_t s_transfer_done;

// Called from the SPI interrupt when a block of pixels has been sent.
// Returns true when giving the semaphore woke a task of higher priority,
// which tells FreeRTOS to switch to it when the interrupt ends.
static bool on_transfer_done(esp_lcd_panel_io_handle_t io,
                             esp_lcd_panel_io_event_data_t *event_data,
                             void *user_ctx)
{
    BaseType_t task_woken = pdFALSE;
    xSemaphoreGiveFromISR(s_transfer_done, &task_woken);
    return task_woken == pdTRUE;
}

// Switches the backlight on; low is on. This is done last in
// m9_display_init(), so that the panel is never lit while it still shows the
// random contents of its memory after power-on.
static esp_err_t switch_backlight_on(void)
{
    const gpio_config_t config = {
        .pin_bit_mask = 1ULL << M9_DISPLAY_BACKLIGHT_GPIO,
        .mode = GPIO_MODE_OUTPUT,
    };
    esp_err_t err = gpio_set_level(M9_DISPLAY_BACKLIGHT_GPIO, 0);
    if (err != ESP_OK) {
        return err;
    }
    return gpio_config(&config);
}

esp_err_t m9_display_init(void)
{
    if (s_panel != NULL) {
        return ESP_OK;
    }

    s_transfer_done = xSemaphoreCreateBinary();
    if (s_transfer_done == NULL) {
        return ESP_ERR_NO_MEM;
    }

    esp_err_t err = m9_board_init();
    if (err != ESP_OK) {
        return err;
    }

    const esp_lcd_panel_io_spi_config_t io_config = {
        .cs_gpio_num = M9_DISPLAY_CS_GPIO,
        .dc_gpio_num = M9_DISPLAY_DC_GPIO,
        .spi_mode = 0,
        .pclk_hz = DISPLAY_SPI_HZ,
        // Blocks that may wait to be sent. PLUGH sends one at a time and
        // waits for it, so a short queue is enough.
        .trans_queue_depth = 4,
        .on_color_trans_done = on_transfer_done,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
    };
    esp_lcd_panel_io_handle_t io = NULL;
    err = esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)M9_SPI_HOST, &io_config, &io);
    if (err != ESP_OK) {
        return err;
    }

    const esp_lcd_panel_dev_config_t panel_config = {
        .reset_gpio_num = M9_DISPLAY_RESET_GPIO,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        // RGB565: 5 bits red, 6 green, 5 blue. The text screen builds its
        // pixels in this form.
        .bits_per_pixel = 16,
    };
    esp_lcd_panel_handle_t panel = NULL;
    err = esp_lcd_new_panel_st7789(io, &panel_config, &panel);
    if (err != ESP_OK) {
        return err;
    }

    // The panel is 240x320 and mounted sideways: swap the axes and mirror
    // one of them to get a 320x240 landscape picture. This panel type also
    // needs its colours inverted.
    if ((err = esp_lcd_panel_reset(panel)) != ESP_OK ||
        (err = esp_lcd_panel_init(panel)) != ESP_OK ||
        (err = esp_lcd_panel_invert_color(panel, true)) != ESP_OK ||
        (err = esp_lcd_panel_swap_xy(panel, true)) != ESP_OK ||
        (err = esp_lcd_panel_mirror(panel, false, true)) != ESP_OK ||
        (err = esp_lcd_panel_disp_on_off(panel, true)) != ESP_OK) {
        return err;
    }

    s_panel = panel;
    return switch_backlight_on();
}

uint8_t *m9_display_alloc_pixels(int width, int height)
{
    // MALLOC_CAP_DMA: memory the SPI hardware can read by itself. That
    // rules out the extra memory (PSRAM).
    size_t bytes = (size_t)width * (size_t)height * M9_DISPLAY_BYTES_PER_PIXEL;
    return heap_caps_calloc(1, bytes, MALLOC_CAP_DMA);
}

esp_err_t m9_display_draw(int x, int y, int width, int height, const uint8_t *pixels)
{
    if (s_panel == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    // A block that falls outside the screen, or is larger than the bus
    // sends in one go, is a mistake of the caller. Refuse it: the panel
    // would wrap it around, or the driver would cut it off.
    if (pixels == NULL || width <= 0 || height <= 0 ||
        x < 0 || y < 0 ||
        x + width > M9_DISPLAY_WIDTH || y + height > M9_DISPLAY_HEIGHT ||
        width * height * M9_DISPLAY_BYTES_PER_PIXEL > M9_SPI_MAX_TRANSFER_BYTES) {
        return ESP_ERR_INVALID_ARG;
    }

    esp_err_t err = esp_lcd_panel_draw_bitmap(s_panel, x, y, x + width, y + height, pixels);
    if (err != ESP_OK) {
        return err;
    }

    // The pixels are sent in the background. Wait until they are out, so the
    // caller may reuse its buffer straight away.
    xSemaphoreTake(s_transfer_done, portMAX_DELAY);
    return ESP_OK;
}

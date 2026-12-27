// SPDX-License-Identifier: GPL-3.0-or-later
//
// Pixel output to the 320x240 colour display of the ThinkNode M9.

#pragma once

#include <stdint.h>

#include "esp_err.h"

#define M9_DISPLAY_WIDTH    320
#define M9_DISPLAY_HEIGHT   240

// Bytes per pixel in the buffers passed to m9_display_draw().
#define M9_DISPLAY_BYTES_PER_PIXEL  2

// Switches the display on. Call once, before any drawing.
esp_err_t m9_display_init(void);

// Allocates a pixel buffer that m9_display_draw() can send without copying.
// Returns NULL when out of memory.
uint8_t *m9_display_alloc_pixels(int width, int height);

// Draws a rectangle of pixels and returns when the display has received it.
// `pixels` holds width * height pixels, row by row, each pixel as RGB565
// with the high byte first.
esp_err_t m9_display_draw(int x, int y, int width, int height, const uint8_t *pixels);

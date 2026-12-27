# SPDX-License-Identifier: GPL-3.0-or-later
#
# Drivers for the hardware of the Elecrow ThinkNode M9, and the text screen
# built on them.

idf_component_register(SRCS "m9_board.c"
                            "m9_curses.c"
                            "m9_display.c"
                            "m9_font_data.c"
                            "m9_keyboard.c"
                            "m9_sdcard.c"
                            "m9_textscreen.c"
                    INCLUDE_DIRS "include"
                    PRIV_INCLUDE_DIRS "."
                    REQUIRES driver
                    PRIV_REQUIRES esp_lcd fatfs sdmmc)

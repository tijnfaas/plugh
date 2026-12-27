# SPDX-License-Identifier: GPL-3.0-or-later
idf_component_register(SRCS "main.c"
                            "m9_board.c"
                            "m9_console.c"
                            "m9_display.c"
                            "m9_keyboard.c"
                            "m9_sdcard.c"
                            "m9_textscreen.c"
                    INCLUDE_DIRS "."
                    EMBED_FILES "../assets/Advent.z5")

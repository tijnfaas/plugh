# SPDX-License-Identifier: GPL-3.0-or-later

idf_component_register(SRCS "main.c" "library.c" "session.c" "settings.c" "settings_screen.c"
                            "stories.c" "story_menu.c" "transfer_screen.c" "transfer_server.c" "ui.c" "url.c"
                            "wifi.c" "wifi_auto.c" "wifi_screen.c" "wifi_store.c"
                    INCLUDE_DIRS "."
                    EMBED_TXTFILES "transfer_page.html")

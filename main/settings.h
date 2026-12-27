// SPDX-License-Identifier: GPL-3.0-or-later
//
// The settings the player chooses, kept on the SD card in
// /sdcard/plugh/settings.txt as lines of the form name=value.

#pragma once

#include "m9_textscreen.h"

// The size of the text. Large when nothing was chosen yet.
m9_text_size_t settings_text_size(void);

// The colour theme. M9_THEME_DEFAULT when nothing was chosen yet.
m9_theme_t settings_theme(void);

// Remember a choice for the next start.
void settings_set_text_size(m9_text_size_t size);
void settings_set_theme(m9_theme_t theme);

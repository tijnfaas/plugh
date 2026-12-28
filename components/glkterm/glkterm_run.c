// SPDX-License-Identifier: GPL-3.0-or-later

#include "glkterm_run.h"

#include <setjmp.h>
#include <stddef.h>
#include <string.h>

// GlkTerm's own main(), renamed by the build (see CMakeLists.txt).
int glkterm_main(int argc, char *argv[]);

static jmp_buf s_return_point;

// Read and cleared by GlkTerm's event loop (src/gtevent.c).
int glkterm_skip_paging_once;

// Read by GlkTerm when the Glk program names its game file (src/gtfref.c).
// NULL means: save next to the game file.
char *glkterm_save_folder;

// Room for the path of the save folder, including the closing zero.
#define SAVE_FOLDER_BYTES 200
static char s_save_folder[SAVE_FOLDER_BYTES];

void glkterm_set_save_folder(const char *path)
{
    if (path == NULL || strlen(path) >= sizeof(s_save_folder)) {
        glkterm_save_folder = NULL;
        return;
    }
    strcpy(s_save_folder, path);
    glkterm_save_folder = s_save_folder;
}

// Read and cleared by GlkTerm's event loop (src/gtevent.c).
int glkterm_size_changed;

void glkterm_screen_size_changed(void)
{
    glkterm_size_changed = 1;
}

void glkterm_skip_first_page_breaks(void)
{
    glkterm_skip_paging_once = 1;
}

// GlkTerm calls exit() when the Glk program ends; the build sends that call
// here. Jump back into glkterm_run(), which then returns to its caller.
void glkterm_leave(int status)
{
    (void)status;
    longjmp(s_return_point, 1);
}

void glkterm_run(int argument_count, char **arguments)
{
    if (setjmp(s_return_point) == 0) {
        glkterm_main(argument_count, arguments);
    }
}

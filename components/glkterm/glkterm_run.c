// SPDX-License-Identifier: GPL-3.0-or-later

#include "glkterm_run.h"

#include <setjmp.h>

// GlkTerm's own main(), renamed by the build (see CMakeLists.txt).
int glkterm_main(int argc, char *argv[]);

static jmp_buf s_return_point;

// Read and cleared by GlkTerm's event loop (src/gtevent.c).
int glkterm_skip_paging_once;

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

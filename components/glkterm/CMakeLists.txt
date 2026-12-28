# SPDX-License-Identifier: GPL-3.0-or-later
#
# GlkTerm, a Glk library for text screens, built as an ESP-IDF component.
# The sources in src/ are a copy with documented changes; see README.md.
#
# Glk is the input/output layer that interactive fiction interpreters are
# written against. GlkTerm draws through curses; the m9 component provides
# the part of curses it needs.

set(glkterm_sources
    src/main.c src/gtevent.c src/gtfref.c src/gtgestal.c src/gtinput.c
    src/gtmessag.c src/gtmessin.c src/gtmisc.c src/gtstream.c src/gtstyle.c
    src/gtw_blnk.c src/gtw_buf.c src/gtw_grid.c src/gtw_pair.c src/gtwindow.c
    src/gtschan.c src/gtblorb.c src/cgunicod.c src/cgdate.c src/gi_dispa.c
    src/gi_blorb.c)

idf_component_register(SRCS ${glkterm_sources} "glkterm_run.c" "grid_keeper.c"
                    INCLUDE_DIRS "include" "src"
                    PRIV_REQUIRES m9)

# GlkTerm is written in an older dialect of C than ESP-IDF uses by default,
# and it is third-party code: do not let its warnings stop the build.
set_source_files_properties(${glkterm_sources} PROPERTIES
    COMPILE_OPTIONS "-std=gnu89;-w")

# GlkTerm has its own main(). Rename it, so that PLUGH can call it.
set_property(SOURCE src/main.c APPEND PROPERTY
    COMPILE_DEFINITIONS "main=glkterm_main")

# GlkTerm ends the program with exit(). Send that to glkterm_run.c instead,
# which returns to its caller.
set_property(SOURCE src/gtmisc.c APPEND PROPERTY
    COMPILE_DEFINITIONS "exit=glkterm_leave")

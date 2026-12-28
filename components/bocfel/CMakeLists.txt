# SPDX-License-Identifier: GPL-3.0-or-later
#
# Bocfel, the Z-machine interpreter, built as an ESP-IDF component.
# The sources in src/ are a copy with one documented change; see README.md.
#
# Bocfel is built as a Glk program: all its input and output goes through
# the Glk library in the glkterm component.

set(bocfel_sources
    src/blorb.cpp src/branch.cpp src/dict.cpp src/iff.cpp src/io.cpp
    src/mathop.cpp src/meta.cpp src/memory.cpp src/objects.cpp src/options.cpp
    src/osdep.cpp src/patches.cpp src/process.cpp src/random.cpp src/screen.cpp
    src/sound.cpp src/stack.cpp src/stash.cpp src/unicode.cpp src/util.cpp
    src/zterp.cpp src/glkstart.cpp src/glkautosave.cpp)

idf_component_register(SRCS ${bocfel_sources} "bocfel_run.cpp" "autosave_guard.c"
                    INCLUDE_DIRS "include"
                    PRIV_INCLUDE_DIRS "src"
                    PRIV_REQUIRES glkterm
                    LDFRAGMENTS "linker.lf")

# Build Bocfel for Glk, using the Unix flavour of the start-up interface,
# which is the one GlkTerm provides.
target_compile_definitions(${COMPONENT_LIB} PRIVATE ZTERP_GLK ZTERP_GLK_UNIX)

# PLUGH decides where the autosave file lives (see bocfel_run.cpp), so leave
# out Bocfel's own answer to that question.
set_source_files_properties(src/osdep.cpp PROPERTIES
    COMPILE_DEFINITIONS "have_zterp_os_autosave_name")

# Third-party code: do not let its warnings stop the build.
target_compile_options(${COMPONENT_LIB} PRIVATE -w)

# GlkTerm calls these two entry points of Bocfel. Nothing else refers to
# them, so tell the linker to keep them.
target_link_libraries(${COMPONENT_LIB} INTERFACE "-u glk_main" "-u glkunix_startup_code")

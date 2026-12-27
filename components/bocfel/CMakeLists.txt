# SPDX-License-Identifier: GPL-3.0-or-later
#
# Bocfel, the Z-machine interpreter, built as an ESP-IDF component.
# The sources in src/ are a copy with one documented change; see README.md.
#
# Bocfel is built in its plain-terminal mode: it reads the standard input and
# writes the standard output. PLUGH points those at the M9 console.

set(bocfel_sources
    src/blorb.cpp src/branch.cpp src/dict.cpp src/iff.cpp src/io.cpp
    src/mathop.cpp src/meta.cpp src/memory.cpp src/objects.cpp src/options.cpp
    src/osdep.cpp src/patches.cpp src/process.cpp src/random.cpp src/screen.cpp
    src/sound.cpp src/stack.cpp src/stash.cpp src/unicode.cpp src/util.cpp
    src/zterp.cpp)

idf_component_register(SRCS ${bocfel_sources} "bocfel_run.cpp"
                    INCLUDE_DIRS "include"
                    PRIV_INCLUDE_DIRS "src")

# Bocfel has its own main(). Rename it, so that PLUGH can call it.
set_source_files_properties(src/zterp.cpp PROPERTIES
    COMPILE_DEFINITIONS "main=bocfel_main")

# PLUGH decides where the autosave file lives (see bocfel_run.cpp), so leave
# out Bocfel's own answer to that question.
set_source_files_properties(src/osdep.cpp PROPERTIES
    COMPILE_DEFINITIONS "have_zterp_os_autosave_name")

# Third-party code: do not let its warnings stop the build.
target_compile_options(${COMPONENT_LIB} PRIVATE -w)

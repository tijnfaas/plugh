// SPDX-License-Identifier: GPL-3.0-or-later

#include "bocfel_run.h"

#include <cstdio>
#include <exception>
#include <ext/stdio_sync_filebuf.h>
#include <iostream>
#include <optional>
#include <string>

#include "options.h"
#include "osdep.h"

// Bocfel's own main(), renamed by the build (see CMakeLists.txt).
int bocfel_main(int argc, char **argv);

static std::optional<std::string> s_autosave_path;

// Bocfel asks the operating system layer where its autosave file lives.
// The build leaves out Bocfel's own answer (see CMakeLists.txt); this is ours.
std::optional<std::string> zterp_os_autosave_name()
{
    return s_autosave_path;
}

extern "C" int bocfel_run(const char *story_path, const char *autosave_path)
{
    // std::cin and std::cout were bound to the firmware's serial console
    // when the firmware started. Bind them to the standard streams of this
    // task, which may have been pointed elsewhere.
    static __gnu_cxx::stdio_sync_filebuf<char> input_buffer(stdin);
    static __gnu_cxx::stdio_sync_filebuf<char> output_buffer(stdout);
    std::cin.rdbuf(&input_buffer);
    std::cout.rdbuf(&output_buffer);

    if (autosave_path != nullptr) {
        s_autosave_path = autosave_path;
        options.autosave = true;
    }

    std::string program = "bocfel";
    std::string story = story_path;
    char *arguments[] = { program.data(), story.data(), nullptr };

    try {
        return bocfel_main(2, arguments);
    } catch (const std::exception &error) {
        std::printf("\n[Interpreter error: %s]\n", error.what());
    } catch (...) {
        std::printf("\n[Interpreter error]\n");
    }
    return 1;
}

// SPDX-License-Identifier: GPL-3.0-or-later

#include "bocfel_run.h"

#include <sys/stat.h>

#include <optional>
#include <string>

#include "glkterm_run.h"
#include "options.h"
#include "osdep.h"

static std::optional<std::string> s_autosave_path;

// Bocfel asks the operating system layer where its autosave file lives.
// The build leaves out Bocfel's own answer (see CMakeLists.txt); this is ours.
std::optional<std::string> zterp_os_autosave_name()
{
    return s_autosave_path;
}

extern "C" void bocfel_run(const char *story_path, const char *autosave_path,
                           const char *save_folder)
{
    glkterm_set_save_folder(save_folder);

    if (autosave_path != nullptr) {
        s_autosave_path = autosave_path;
        options.autosave = true;

        // When there is an autosave, Bocfel resumes the story and replays
        // what was on the screen. Start at the end of that replay.
        struct stat autosave_info;
        if (stat(autosave_path, &autosave_info) == 0) {
            glkterm_skip_first_page_breaks();
        }
    }

    // After a restore the player asked for, do not replay the whole story
    // so far: on a small screen that is many pages.
    options.disable_history_playback = true;

    // The command line GlkTerm is started with. "-ml no" gives the bottom
    // line of the screen to the story instead of reserving it for messages.
    std::string program = "plugh";
    std::string message_line = "-ml";
    std::string no = "no";
    std::string story = story_path;
    char *arguments[] = {
        program.data(), message_line.data(), no.data(), story.data(), nullptr,
    };

    // GlkTerm starts Bocfel through its Glk entry points.
    glkterm_run(4, arguments);
}

extern "C" void bocfel_screen_size_changed(void)
{
    glkterm_screen_size_changed();
}

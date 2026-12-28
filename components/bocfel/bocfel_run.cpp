// SPDX-License-Identifier: GPL-3.0-or-later
//
// Starts the Bocfel interpreter for PLUGH. See include/bocfel_run.h.
//
// Bocfel is a Glk program: it does not start by itself but is started by the
// Glk library, GlkTerm, which first sets up the screen. So starting Bocfel
// means starting GlkTerm with the story on its command line. What PLUGH
// wants different from Bocfel's defaults is set here, before that.

#include "bocfel_run.h"

#include <optional>
#include <string>

#include "autosave_guard.h"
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

        // The power may have failed while the autosave was being written.
        // When there is an autosave to continue from, Bocfel resumes the
        // story and replays what was on the screen. Start at the end of
        // that replay.
        bool resuming = autosave_guard_recover(autosave_path);
        if (resuming) {
            glkterm_skip_first_page_breaks();
        }

        // The autosave holds the story, not what it had drawn in its upper
        // window: the status line, or a box or a menu. GlkTerm keeps that
        // in a file next to the autosave and puts it back when resuming.
        std::string screen_path = std::string(autosave_path) + ".screen";
        glkterm_keep_grid(screen_path.c_str(), resuming);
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

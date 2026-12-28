// SPDX-License-Identifier: GPL-3.0-or-later
//
// Recovery of the autosave after a power failure. See autosave_guard.h.

#include "autosave_guard.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

// An autosave is an IFF file: the letters "FORM", then the number of bytes
// that follow as four bytes, the most significant first.
#define IFF_HEADER_BYTES    8

// Room for the path of an autosave file plus AUTOSAVE_NEW_SUFFIX.
#define PATH_BYTES          256

// True when the file at `path` is a complete autosave. Bocfel fills in the
// number of bytes last, so in a file that was not finished the number does
// not match the size of the file.
static bool is_complete(const char *path)
{
    struct stat info;
    if (stat(path, &info) != 0 || info.st_size < IFF_HEADER_BYTES) {
        return false;
    }

    FILE *file = fopen(path, "rb");
    if (file == NULL) {
        return false;
    }
    uint8_t header[IFF_HEADER_BYTES];
    size_t read = fread(header, 1, sizeof(header), file);
    fclose(file);
    if (read != sizeof(header) || memcmp(header, "FORM", 4) != 0) {
        return false;
    }

    uint32_t bytes_after_header = ((uint32_t)header[4] << 24) | ((uint32_t)header[5] << 16) |
                                  ((uint32_t)header[6] << 8) | (uint32_t)header[7];
    return (uint64_t)bytes_after_header + IFF_HEADER_BYTES == (uint64_t)info.st_size;
}

bool autosave_guard_recover(const char *autosave_path)
{
    char new_path[PATH_BYTES];
    int length = snprintf(new_path, sizeof(new_path), "%s%s", autosave_path, AUTOSAVE_NEW_SUFFIX);
    if (length < 0 || (size_t)length >= sizeof(new_path)) {
        return is_complete(autosave_path);
    }

    if (is_complete(new_path)) {
        // The power failed after the new autosave was written and before
        // it had taken the place of the old one. Finish that.
        remove(autosave_path);
        if (rename(new_path, autosave_path) != 0) {
            printf("Could not put %s in place.\n", new_path);
        }
    } else {
        // What is left of a write that was not finished, if anything.
        remove(new_path);
    }

    if (!is_complete(autosave_path)) {
        // Nothing to continue from. A file that is not an autosave would
        // only make the interpreter complain.
        remove(autosave_path);
        return false;
    }
    return true;
}

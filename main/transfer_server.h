// SPDX-License-Identifier: GPL-3.0-or-later
//
// The transfer page: a small web server on the M9 with which the player
// manages the stories from a browser on the same network. The page lists
// the stories and can add, rename and delete them.
//
// The page asks for a code, which the M9 shows on its screen: only someone
// who can see the M9 can change its stories. After a few wrong codes there
// is a new code. The connection is plain http, not encrypted.

#pragma once

#include <stdbool.h>

// Room for the code, including the closing zero.
#define TRANSFER_CODE_BYTES     5

// Room for a line that says what the page did last, including the zero.
#define TRANSFER_EVENT_BYTES    80

// Starts the server with a new code. Wi-Fi must be connected. Returns false
// when the server cannot be started.
bool transfer_server_start(void);

// Stops the server. The page can no longer be reached.
void transfer_server_stop(void);

// Fills `code`, a buffer of TRANSFER_CODE_BYTES, with the code the page
// asks for, and `event`, a buffer of TRANSFER_EVENT_BYTES, with what the
// page did last ("" when nothing yet). Returns a number that changes
// whenever either of the two has changed.
unsigned transfer_server_status(char *code, char *event);

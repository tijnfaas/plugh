// SPDX-License-Identifier: GPL-3.0-or-later
//
// Reading values from the query part of a web address, the part after the
// question mark: "name=Lost%20Pig.z8&to=Pig.z8".

#pragma once

#include <stdbool.h>
#include <stddef.h>

// Finds the value of `key` in `query` and decodes it: "%20" becomes a space
// and "+" too. Fills `value`, a buffer of `value_bytes`, and returns true.
// Returns false when the key is not there, the value does not fit, or the
// value is not properly encoded; `value` is then the empty string.
bool url_query_value(const char *query, const char *key, char *value, size_t value_bytes);

// SPDX-License-Identifier: GPL-3.0-or-later
//
// Reading values from the query part of a web address. See url.h.
//
// The values come straight from the network. Everything here is written to
// refuse what is not properly formed, and never to write beyond a buffer.

#include "url.h"

#include <string.h>

// The value of a hexadecimal digit, or -1 when `character` is not one.
static int hex_value(char character)
{
    if (character >= '0' && character <= '9') {
        return character - '0';
    }
    if (character >= 'a' && character <= 'f') {
        return character - 'a' + 10;
    }
    if (character >= 'A' && character <= 'F') {
        return character - 'A' + 10;
    }
    return -1;
}

// Decodes `length` characters of encoded text into `value`. Returns false
// when the result does not fit or the text is not properly encoded.
static bool decode(const char *encoded, size_t length, char *value, size_t value_bytes)
{
    size_t written = 0;
    for (size_t i = 0; i < length; i++) {
        char character = encoded[i];
        if (character == '+') {
            character = ' ';
        } else if (character == '%') {
            // Two hexadecimal digits must follow.
            if (i + 2 >= length) {
                return false;
            }
            int high = hex_value(encoded[i + 1]);
            int low = hex_value(encoded[i + 2]);
            if (high < 0 || low < 0) {
                return false;
            }
            character = (char)(high * 16 + low);
            i += 2;
        }
        // A zero byte would end the value early and hide what follows.
        if (character == '\0' || written + 1 >= value_bytes) {
            return false;
        }
        value[written] = character;
        written++;
    }
    value[written] = '\0';
    return true;
}

bool url_query_value(const char *query, const char *key, char *value, size_t value_bytes)
{
    if (value_bytes == 0) {
        return false;
    }
    value[0] = '\0';

    size_t key_length = strlen(key);
    const char *pair = query;
    while (*pair != '\0') {
        size_t pair_length = strcspn(pair, "&");
        if (pair_length > key_length && strncmp(pair, key, key_length) == 0 &&
            pair[key_length] == '=') {
            const char *encoded = pair + key_length + 1;
            if (decode(encoded, pair_length - key_length - 1, value, value_bytes)) {
                return true;
            }
            value[0] = '\0';
            return false;
        }
        pair += pair_length;
        if (*pair == '&') {
            pair++;
        }
    }
    return false;
}

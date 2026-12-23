/**
 * @file greeting.c
 * @brief Implementation of greeting.h.
 */
#include "greeting.h"

#include <stdio.h>

bool greeting_format(char *out, size_t out_size, const char *name) {
    if (out == NULL || out_size == 0) {
        return false;
    }
    const char *who = (name != NULL && name[0] != '\0') ? name : "world";

    /* snprintf returns the length it wanted to write, which is how truncation shows up. */
    const int needed = snprintf(out, out_size, "Hello, %s!", who);
    return needed >= 0 && (size_t)needed < out_size;
}

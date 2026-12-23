/**
 * @file bug_leak.c
 * @brief DELIBERATELY BROKEN: memory leak on an early-return error path.
 *
 * This file exists to show a tool report. Do not copy it. Build with: make bugs
 * The leak is reported by LeakSanitizer (part of AddressSanitizer on Linux) when the
 * process exits, and by Valgrind. LeakSanitizer is not available on Apple Silicon macOS.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Returns a heap copy of `text` in upper case, or NULL if it contains a digit. */
static char *shout(const char *text)
{
    size_t len = strlen(text);
    char *copy = malloc(len + 1u);
    if (copy == NULL) {
        return NULL;
    }
    for (size_t i = 0; i <= len; i++) {
        if (text[i] >= '0' && text[i] <= '9') {
            return NULL; /* BUG: `copy` is still allocated and its only pointer dies here */
        }
        copy[i] = (text[i] >= 'a' && text[i] <= 'z') ? (char)(text[i] - 'a' + 'A') : text[i];
    }
    return copy;
}

int main(void)
{
    const char *inputs[] = {"hello", "abc123", "route66"};
    for (size_t i = 0; i < 3; i++) {
        char *loud = shout(inputs[i]);
        printf("%s -> %s\n", inputs[i], loud != NULL ? loud : "(rejected)");
        free(loud);
    }
    return 0;
}

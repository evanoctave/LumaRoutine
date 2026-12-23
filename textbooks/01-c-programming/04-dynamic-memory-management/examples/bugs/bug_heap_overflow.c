/**
 * @file bug_heap_overflow.c
 * @brief DELIBERATELY BROKEN: heap buffer overflow by one byte (no room for the NUL).
 *
 * This file exists to show a tool report. Do not copy it. Build with: make bugs
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char *duplicate(const char *s)
{
    size_t len = strlen(s);
    char *copy = malloc(len); /* BUG: should be len + 1 */
    if (copy == NULL) {
        return NULL;
    }
    for (size_t i = 0; i <= len; i++) {
        copy[i] = s[i]; /* the final iteration writes the '\0' one past the block */
    }
    return copy;
}

int main(void)
{
    char *name = duplicate("sensor-7");
    if (name == NULL) {
        return 1;
    }
    printf("name = %s\n", name);
    free(name);
    return 0;
}

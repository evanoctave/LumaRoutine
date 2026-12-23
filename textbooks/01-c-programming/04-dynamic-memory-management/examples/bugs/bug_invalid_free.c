/**
 * @file bug_invalid_free.c
 * @brief DELIBERATELY BROKEN: free() is given a pointer that malloc never returned
 *        (the pointer was advanced while parsing).
 *
 * This file exists to show a tool report. Do not copy it. Build with: make bugs
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void)
{
    char *line = malloc(32);
    if (line == NULL) {
        return 1;
    }
    strcpy(line, "   padded text");

    while (*line == ' ') {
        line++; /* skip leading spaces - and lose the address malloc returned */
    }
    printf("trimmed: \"%s\"\n", line);

    free(line); /* BUG: points 3 bytes inside the block, not at its start */
    return 0;
}

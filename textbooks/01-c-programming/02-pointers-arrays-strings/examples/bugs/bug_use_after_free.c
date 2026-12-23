/*
 * bug_use_after_free.c - DELIBERATELY BROKEN. Demonstrates undefined behaviour.
 *
 * Bug: `line` still holds the address of a heap block after free(). The heap is covered
 * in chapter 1.04; this file is here because use-after-free is the dangling pointer you
 * will meet most often, and its report has three stacks instead of one.
 * Expected AddressSanitizer report: heap-use-after-free, READ of size 1.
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
    strcpy(line, "status=ok"); /* fits: 10 bytes into 32 */
    free(line);

    printf("first char = %c\n", line[0]); /* BUG: line is dangling */
    return 0;
}

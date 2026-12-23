/**
 * @file bug_uninit_read.c
 * @brief DELIBERATELY BROKEN: a field of a malloc'ed struct is read before it is written.
 *
 * This file exists to show a tool report. Do not copy it. Build with: make bugs
 * AddressSanitizer does NOT detect this class: the address is valid, only the value is
 * garbage. Use Valgrind (make run-bug-uninit-valgrind) or clang's MemorySanitizer on Linux.
 */
#include <stdio.h>
#include <stdlib.h>

struct sample {
    int value;
    int valid; /* never set by sample_new() */
};

static struct sample *sample_new(int value)
{
    struct sample *s = malloc(sizeof *s); /* BUG: malloc does not zero; calloc would */
    if (s == NULL) {
        return NULL;
    }
    s->value = value;
    return s;
}

int main(void)
{
    struct sample *s = sample_new(42);
    if (s == NULL) {
        return 1;
    }
    if (s->valid) { /* the branch depends on whatever bytes were in the heap */
        printf("valid sample: %d\n", s->value);
    } else {
        printf("sample rejected\n");
    }
    free(s);
    return 0;
}

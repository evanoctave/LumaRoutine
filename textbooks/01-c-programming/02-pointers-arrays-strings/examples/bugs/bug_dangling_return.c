/*
 * bug_dangling_return.c - DELIBERATELY BROKEN. Demonstrates undefined behaviour.
 *
 * Bug: format_id() hands back the address of its own local array. The array dies when the
 * function returns; the caller is left with a pointer into a dead stack frame.
 * Expected AddressSanitizer report: stack-use-after-return, READ (needs the runtime
 * option detect_stack_use_after_return=1 on toolchains where it is not the default).
 */
#include <stdio.h>

static void format_id(unsigned id, const char **out)
{
    char text[16];

    snprintf(text, sizeof text, "node-%u", id);
    *out = text; /* BUG: text does not outlive this call */
}

int main(void)
{
    const char *label = NULL;

    format_id(7u, &label);
    printf("label starts with '%c'\n", label[0]); /* reads the dead frame */
    return 0;
}

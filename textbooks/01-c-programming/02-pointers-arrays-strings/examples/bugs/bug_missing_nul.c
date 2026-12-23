/*
 * bug_missing_nul.c - DELIBERATELY BROKEN. Demonstrates undefined behaviour.
 *
 * Bug: strncpy fills all 8 bytes of `id` and therefore writes no terminator. strlen then
 * reads past the end of the array looking for a NUL that is not there.
 * Expected AddressSanitizer report: stack-buffer-overflow, READ, inside strlen.
 */
#include <stdio.h>
#include <string.h>

static size_t store_id(const char *text)
{
    char id[8];

    strncpy(id, text, sizeof id); /* BUG: no room left for '\0' when strlen(text) >= 8 */
    return strlen(id);            /* reads id[8], id[9], ... */
}

int main(int argc, char **argv)
{
    const char *text = (argc > 1) ? argv[1] : "SN-00417-A";

    printf("stored id length = %zu\n", store_id(text));
    return 0;
}

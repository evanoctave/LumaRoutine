/*
 * bug_uninit_pointer.c - DELIBERATELY BROKEN. Demonstrates undefined behaviour.
 *
 * Bug: `dest` is never given a value, so it holds whatever bytes were left in its stack
 * slot by earlier calls. Where the write lands depends on the compiler, the flags and
 * the call history - which is why this bug is so hard to reproduce.
 *
 * AddressSanitizer does NOT track initialisation. It can only report the consequence,
 * and only if the garbage happens to be an address it guards. What you get is one of:
 *   - a SEGV / "store to null pointer" report (the garbage was not a mapped address),
 *   - a report about some unrelated object (the garbage pointed into a red zone),
 *   - nothing at all (the garbage was a valid address: silent memory corruption).
 * The compiler warning (-Wuninitialized, part of -Wall) is the real defence.
 */
#include <stdio.h>
#include <string.h>

/* Leaves non-zero bytes behind in stack memory that record() may reuse. */
static void leave_garbage(void)
{
    volatile unsigned char junk[256];

    memset((void *)junk, 0x41, sizeof junk);
}

static void record(int value)
{
    int *dest; /* BUG: no initialiser */

    *dest = value; /* writes through an indeterminate pointer */
}

int main(void)
{
    leave_garbage();
    record(42);
    puts("no crash this time - the write landed somewhere");
    return 0;
}

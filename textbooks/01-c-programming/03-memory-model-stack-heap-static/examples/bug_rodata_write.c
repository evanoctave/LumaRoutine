/*
 * bug_rodata_write.c - DELIBERATE BUG (undefined behaviour). Built by `make all`, run only
 * by `make bug-rodata`.
 *
 * A string literal is an array of char with static storage duration that the program must
 * not modify. Toolchains place it in .rodata, and a hosted OS maps that page read-only, so
 * the write below is stopped by the MMU: SIGSEGV on Linux, SIGBUS on macOS. On a
 * microcontroller .rodata is in flash; the write does not change it either.
 *
 * The type of a literal is char[N] (not const char[N]) for historical reasons, which is
 * why the compiler accepts this without a warning unless -Wwrite-strings is on.
 */
#include <stdio.h>

int main(void)
{
    char *writable_looking = "HELLO"; /* points into .rodata */
    char real_array[] = "HELLO";      /* a 6-byte automatic array initialised by copying */

    real_array[0] = 'J'; /* fine: this is our own copy on the stack */
    printf("array copy modified: %s\n", real_array);
    fflush(stdout);

    writable_looking[0] = 'J'; /* BUG: undefined behaviour, faults on a hosted OS */
    printf("literal modified: %s (you should never see this line)\n", writable_looking);
    return 0;
}

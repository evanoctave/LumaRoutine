/*
 * bug_stack_overflow.c - DELIBERATE CRASH. Built by `make all`, run by `make overflow`
 * (and by `make test`, which only checks that it dies as predicted).
 *
 * Recursion with about 1 KiB of locals per call, far deeper than any default stack allows.
 * On a hosted OS the stack pointer eventually walks into the guard page below the stack
 * and the kernel delivers SIGSEGV. On a microcontroller the same code would quietly
 * overwrite whatever lies below the stack (see mcu/).
 *
 * See it:   make overflow              (SIGSEGV; the shell reports status 139 = 128 + 11)
 *           make SAN=1 overflow        (AddressSanitizer names it: stack-overflow)
 *           gdb -batch -ex run -ex 'bt -3' ./bug_stack_overflow
 *
 * Under AddressSanitizer the "stack used" figure is not the real stack: ASan keeps
 * address-taken locals on a separate fake stack so that it can detect use after return.
 *
 * Usage: ./bug_stack_overflow [max_depth]     (default 100000000; a small value returns)
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define BALLAST 1024

static uintptr_t g_first_frame;

static unsigned long dive(unsigned long depth, unsigned long max_depth)
{
    volatile unsigned char ballast[BALLAST]; /* makes each frame a known, large size */
    unsigned long deepest;

    ballast[0] = (unsigned char)depth;
    if (depth == 1) {
        g_first_frame = (uintptr_t)&ballast[0];
    }
    if (depth % 1000 == 0) {
        /* stderr is unbuffered, so the last line printed before the crash is trustworthy */
        uintptr_t here = (uintptr_t)&ballast[0];

        fprintf(stderr, "depth %7lu  stack used so far: %8" PRIuPTR " bytes\n", depth,
                here < g_first_frame ? g_first_frame - here : here - g_first_frame);
    }
    deepest = depth;
    if (depth < max_depth) {
        deepest = dive(depth + 1, max_depth);
    }
    /* Using ballast after the call stops the compiler from turning this into a loop. */
    return deepest + (ballast[0] & 0u);
}

int main(int argc, char **argv)
{
    unsigned long max_depth = 100000000ul;

    if (argc > 1) {
        max_depth = strtoul(argv[1], NULL, 10);
    }
    printf("returned normally from depth %lu\n", dive(1, max_depth));
    return 0;
}

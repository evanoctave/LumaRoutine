/*
 * vla_frame.c - a variable-length array makes the size of a stack frame a run-time value.
 *
 * Build and run:   make && ./vla_frame
 * Then:            make su      (gcc/clang -fstack-usage marks the function "dynamic")
 *
 * The point: with `unsigned char buf[n]` the compiler cannot tell you, and cannot check,
 * how much stack the function needs. The caller's argument decides. There is no error
 * return: if n is too large the stack pointer simply moves outside the stack.
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define SAFE_LIMIT 256u

/* Returns the distance in bytes between a fixed local of the caller and the lowest byte of
 * the VLA: a direct view of how far this one call pushed the stack. */
static uintptr_t vla_reach(size_t n, uintptr_t caller_local)
{
    unsigned char buffer[n]; /* VLA: storage is carved out of this frame at run time */
    uintptr_t low = (uintptr_t)&buffer[0];

    memset(buffer, 0xA5, n);
    printf("  n = %5zu: sizeof buffer = %5zu (evaluated at run time), reach = %5" PRIuPTR
           " bytes\n",
           n, sizeof buffer, caller_local > low ? caller_local - low : low - caller_local);
    return low;
}

/* The disciplined alternative: a fixed worst-case buffer and an explicit refusal. The
 * frame size is a compile-time constant that -fstack-usage can report. */
static int bounded_copy(const unsigned char *src, size_t n)
{
    unsigned char buffer[SAFE_LIMIT];

    if (n > sizeof buffer) {
        return -1; /* the caller gets an error instead of a corrupted stack */
    }
    memcpy(buffer, src, n);
    return (int)buffer[n > 0 ? n - 1 : 0];
}

int main(void)
{
    static const unsigned char source[SAFE_LIMIT] = {1, 2, 3};
    volatile int anchor = 0;
    size_t sizes[] = {16, 256, 4096, 65536};
    size_t i;

    puts("frame reach of vla_reach(n):");
    for (i = 0; i < sizeof sizes / sizeof sizes[0]; i++) {
        (void)vla_reach(sizes[i], (uintptr_t)&anchor);
    }

    printf("bounded_copy(n = 3)    -> %d\n", bounded_copy(source, 3));
    printf("bounded_copy(n = 4096) -> %d (refused: larger than the %u-byte buffer)\n",
           bounded_copy(source, 4096), SAFE_LIMIT);
    return 0;
}

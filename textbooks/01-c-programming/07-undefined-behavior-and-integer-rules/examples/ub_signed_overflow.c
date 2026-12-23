/*
 * ub_signed_overflow.c - DELIBERATE UNDEFINED BEHAVIOUR. Not part of `make`.
 *
 * Signed overflow is undefined, so an optimizer may reason as if it cannot
 * happen. What this program prints depends on compiler, version and flags.
 */
#include <limits.h>
#include <stdio.h>

/* noinline + volatile inputs keep the compiler from seeing the constants. */
__attribute__((noinline)) int next_is_bigger(int x)
{
    return x + 1 > x;
}

/* Intended as "run three times"; breaks when start + 3 does not fit in int. */
__attribute__((noinline)) int iterations(int start)
{
    int count = 0;
    for (int i = start; i < start + 3; i++) {
        count++;
        if (count > 10) {
            break; /* safety net so that no build can spin forever */
        }
    }
    return count;
}

int main(void)
{
    volatile int big = INT_MAX;
    volatile int near_big = INT_MAX - 1;

    printf("next_is_bigger(INT_MAX) = %d\n", next_is_bigger(big));
    printf("iterations(INT_MAX - 1) = %d\n", iterations(near_big));
    return 0;
}

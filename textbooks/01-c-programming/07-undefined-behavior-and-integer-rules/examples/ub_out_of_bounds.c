/*
 * ub_out_of_bounds.c - DELIBERATE UNDEFINED BEHAVIOUR. Not part of `make`.
 *
 * The loop reads table[4] of a four-element array. The only way for the
 * function to finish without that read is to return 1 from inside the loop,
 * and an optimizer is allowed to notice.
 */
#include <stdio.h>

int table[4] = {10, 20, 30, 40};

__attribute__((noinline)) int is_known(int v)
{
    for (int i = 0; i <= 4; i++) { /* BUG: should be i < 4 */
        if (table[i] == v) {
            return 1;
        }
    }
    return 0;
}

int main(void)
{
    volatile int wanted = 12345;

    printf("is_known(12345) = %d\n", is_known(wanted));
    return 0;
}

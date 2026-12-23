/*
 * ub_shift.c - DELIBERATE UNDEFINED BEHAVIOUR. Not part of `make`.
 *
 * A shift count equal to or larger than the width of the promoted left operand
 * is undefined. The same expression is evaluated twice: once with a count the
 * compiler can see, once with a count it cannot.
 */
#include <stdio.h>

static unsigned bit(unsigned n)
{
    return 1u << n;
}

int main(void)
{
    volatile unsigned hidden = 32;

    printf("count visible to compiler: 1u << 32 = %u\n", bit(32));
    printf("count known only at run time:  1u << 32 = %u\n", bit(hidden));
    return 0;
}

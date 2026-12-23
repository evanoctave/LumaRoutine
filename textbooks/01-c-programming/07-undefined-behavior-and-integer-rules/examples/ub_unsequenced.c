/*
 * ub_unsequenced.c - DELIBERATE UNDEFINED BEHAVIOUR. Not part of `make`.
 *
 * `i` is modified twice with no sequence point between the modifications.
 */
#include <stdio.h>

int main(void)
{
    int i = 5;
    i = i++ + 1; /* BUG */
    printf("i = i++ + 1 gives %d\n", i);

    int j = 5;
    int k = j++ * 10 + j; /* BUG: unsequenced read and modification of j */
    printf("j++ * 10 + j gives %d\n", k);
    return 0;
}

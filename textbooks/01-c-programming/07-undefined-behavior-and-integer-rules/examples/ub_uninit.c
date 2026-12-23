/*
 * ub_uninit.c - DELIBERATE UNDEFINED BEHAVIOUR. Not part of `make`.
 *
 * `gain` has no value on the path where `calibrated` is zero.
 */
#include <stdio.h>

__attribute__((noinline)) int gain_for(int calibrated)
{
    int gain;
    if (calibrated) {
        gain = 42;
    }
    return gain;
}

int main(void)
{
    volatile int no = 0;

    printf("gain_for(0) = %d\n", gain_for(no));
    return 0;
}

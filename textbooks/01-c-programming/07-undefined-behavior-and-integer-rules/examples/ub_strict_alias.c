/*
 * ub_strict_alias.c - DELIBERATE UNDEFINED BEHAVIOUR. Not part of `make`.
 *
 * An object declared int is written through a float lvalue. The compiler may
 * assume that an int* and a float* never designate the same object.
 */
#include <stdio.h>

__attribute__((noinline)) int store_both(int *count, float *scale)
{
    *count = 1;
    *scale = 0.0f;
    return *count; /* may be reused from the first store */
}

int main(void)
{
    int object = 0;
    void *alias = &object;

    int r = store_both(&object, alias); /* BUG: same object, two types */
    printf("returned %d, object now holds %d\n", r, object);
    return 0;
}

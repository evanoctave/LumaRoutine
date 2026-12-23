/*
 * 08_restrict.c - what `restrict` promises and what the compiler does with the promise.
 *
 * Build the assembly to see the difference:   make asm   (writes build/08_restrict.s)
 */
#include <stdio.h>

/* No promise: `a`, `b` and `k` might all point at the same int. After the store to *a
 * the compiler must read *k again, because that store may have changed it. */
void add_to_both(int *a, int *b, const int *k)
{
    *a += *k;
    *b += *k;
}

/* Promise: during this call, the object reached through `k` is not modified through any
 * other pointer (and likewise for `a` and `b`). The compiler may read *k once and reuse
 * it. If a caller breaks the promise, the behaviour is undefined - the caller's fault. */
void add_to_both_restrict(int *restrict a, int *restrict b, const int *restrict k)
{
    *a += *k;
    *b += *k;
}

int main(void)
{
    int x = 1, y = 2, k = 10;

    add_to_both(&x, &y, &k);
    printf("distinct objects:         x=%d y=%d\n", x, y);

    x = 1;
    y = 2;
    add_to_both_restrict(&x, &y, &k);
    printf("distinct, restrict:       x=%d y=%d\n", x, y);

    /* Aliased call - legal ONLY for the version without restrict. a and k are the same
     * object, so the second statement must see the updated value: 5 + 5 = 10, then
     * y = 2 + 10 = 12. */
    int v = 5;
    y     = 2;
    add_to_both(&v, &y, &v);
    printf("aliased (a == k), no restrict: v=%d y=%d\n", v, y);

    return 0;
}

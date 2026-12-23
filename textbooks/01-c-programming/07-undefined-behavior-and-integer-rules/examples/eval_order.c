/*
 * eval_order.c - UNSPECIFIED (not undefined) behaviour.
 *
 * The order in which operands and function arguments are evaluated is chosen
 * by the implementation. Every output this program can produce is correct C.
 * Compare `make CC=gcc run` with `make CC=clang run`.
 */
#include <stdio.h>

static int trace(const char *name, int value)
{
    printf("%s ", name);
    return value;
}

static int three(int x, int y, int z)
{
    return x * 100 + y * 10 + z;
}

int main(void)
{
    printf("operands of + evaluated:  ");
    int sum = trace("left", 1) + trace("right", 2);
    printf("| sum = %d\n", sum);

    printf("arguments evaluated:      ");
    int n = three(trace("first", 1), trace("second", 2), trace("third", 3));
    printf("| n = %d\n", n);

    /* Separate statements are the fix when the order matters. */
    printf("forced order:             ");
    int x = trace("first", 1);
    int y = trace("second", 2);
    int z = trace("third", 3);
    printf("| n = %d\n", three(x, y, z));
    return 0;
}

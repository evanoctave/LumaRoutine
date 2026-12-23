/* examples/eval_order.c - the order of evaluation of function arguments is UNSPECIFIED.
 *
 * This program is valid C and has no undefined behaviour, but its output is allowed to differ
 * between compilers, and it does: build it with gcc and with clang and compare. It is kept out
 * of "make test" for that reason.
 *
 * The standard sequences only a few operators left-to-right: && || ?: and the comma operator.
 * For everything else, including the arguments of a call and the operands of +, the compiler
 * may evaluate in any order.
 */
#include <stdio.h>

static int counter;

static int next(void)
{
    counter++;
    return counter;
}

int main(void)
{
    printf("three calls as arguments of one printf: %d %d %d\n", next(), next(), next());

    counter = 0;
    int a = next(); /* separate statements: order is now fixed by the semicolons */
    int b = next();
    int c = next();
    printf("three calls in three statements:        %d %d %d\n", a, b, c);
    return 0;
}

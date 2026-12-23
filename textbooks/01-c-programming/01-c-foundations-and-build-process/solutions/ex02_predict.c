/* solutions/ex02_predict.c - exercise 2, exactly as printed in exercises.md.
 *
 * The two precedence traps are the point of the exercise, so this one file is compiled with
 * -Wno-parentheses (see the Makefile). Without that flag the strict build rejects it, which
 * is the correct outcome for real code.
 */
#include <stdio.h>

static int hits;

static int probe(int v)
{
    hits++;
    return v;
}

int main(void)
{
    unsigned flags = 0x06u;
    int a = 5;
    int b = 0;

    unsigned r1 = flags & 0x04u == 0x04u;
    unsigned r2 = 1u << 2 + 1;
    int r3 = b != 0 && probe(a / b);
    int r4 = probe(0) || probe(7) || probe(9);
    int r5 = hits;
    int r6 = (a++, a + b);

    printf("%u %u %d %d %d %d\n", r1, r2, r3, r4, r5, r6);
    printf("%d %d %d\n", 7 / 2, -7 / 2, -7 % 2);
    return 0;
}

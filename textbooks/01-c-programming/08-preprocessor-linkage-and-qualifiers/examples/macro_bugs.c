/* DELIBERATE MACRO BUGS. Every result below is well-defined C, just not what
 * the caller meant. Do not copy the *_BAD macros into real code. */
#include <stdio.h>

#define DOUBLE_BAD(x) (x) + (x)          /* body not parenthesised */
#define SQUARE_BAD(x) (x * x)            /* parameter not parenthesised */
#define SQUARE_PAREN(x) ((x) * (x))      /* precedence fixed, still evaluates twice */
#define MAX_PAREN(a, b) ((a) > (b) ? (a) : (b))

static inline int square(int x) { return x * x; }
static inline int max_int(int a, int b) { return a > b ? a : b; }

static int reads; /* how many times the "sensor" was read */

static int read_sensor(void)
{
    static const int samples[] = {50, 10, 30, 20};
    int value = samples[reads % 4];
    reads++;
    return value;
}

int main(void)
{
    printf("10 * DOUBLE_BAD(3)     = %d (wanted 60)\n", 10 * DOUBLE_BAD(3));
    printf("SQUARE_BAD(1 + 2)      = %d (wanted 9)\n", SQUARE_BAD(1 + 2));
    printf("SQUARE_PAREN(1 + 2)    = %d\n", SQUARE_PAREN(1 + 2));
    printf("square(1 + 2)          = %d\n", square(1 + 2));

    reads = 0;
    int m = MAX_PAREN(read_sensor(), 40);
    printf("MAX_PAREN: result %d after %d reads (wanted 50 after 1)\n", m, reads);

    reads = 0;
    m = max_int(read_sensor(), 40);
    printf("max_int:   result %d after %d reads\n", m, reads);

    reads = 0;
    int s = SQUARE_PAREN(read_sensor());
    printf("SQUARE_PAREN(read_sensor()) = %d (50 * 10, not a square)\n", s);
    return 0;
}

/*
 * DELIBERATELY UNDEFINED. Each shift below violates C11 6.5.7. Built only by
 * `make ub`, with UBSan, to show what the diagnostics look like. The counts
 * come from argv so the compiler cannot reject them at compile time.
 */
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
    if (argc != 4) {
        fprintf(stderr, "usage: %s 32 31 -1\n", argv[0]);
        return 2;
    }
    int too_wide = atoi(argv[1]);
    int sign_bit = atoi(argv[2]);
    int negative = atoi(argv[3]);

    unsigned a = 1u << too_wide;   /* count >= width of the type   */
    int b = 1 << sign_bit;         /* result not representable     */
    unsigned c = 1u << negative;   /* negative count               */

    printf("a=%u b=%d c=%u  (none of these values means anything)\n", a, b, c);
    return 0;
}

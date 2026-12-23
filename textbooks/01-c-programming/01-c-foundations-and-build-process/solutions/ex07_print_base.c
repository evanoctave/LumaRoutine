/* solutions/ex07_print_base.c - exercise 7: print an unsigned number in any base from 2 to
 * 16 without a buffer, recursively and iteratively.
 */
#include <stdint.h>
#include <stdio.h>

static char digit_char(unsigned digit)
{
    return (char)(digit < 10u ? '0' + digit : 'A' + (digit - 10u));
}

/* Recursive: the digits come out of value % base least-significant first, but must be
 * printed most-significant first. Recursing BEFORE printing makes the call stack hold the
 * pending digits: each frame remembers one digit until the deeper calls have printed theirs.
 * Depth = number of digits, at most 32 (base 2, value >= 2^31). */
static void print_base_recursive(uint32_t value, unsigned base)
{
    if (value >= base) {
        print_base_recursive(value / base, base);
    }
    putchar(digit_char(value % base));
}

/* Iterative, still without a buffer: find the weight of the most significant digit, then
 * peel digits off from the top. Constant stack use. */
static void print_base_iterative(uint32_t value, unsigned base)
{
    uint32_t weight = 1u;
    /* Compare with a division so that weight * base is never computed when it would
     * overflow 32 bits (it would for value >= 2^31 in base 2). */
    while (value / weight >= base) {
        weight *= base;
    }
    while (weight > 0u) {
        putchar(digit_char(value / weight));
        value %= weight;
        weight /= base;
    }
}

static void show(uint32_t value, unsigned base)
{
    printf("%10lu in base %2u: ", (unsigned long)value, base);
    print_base_recursive(value, base);
    printf(" | ");
    print_base_iterative(value, base);
    putchar('\n');
}

int main(void)
{
    show(0u, 2u);
    show(5u, 2u);
    show(255u, 16u);
    show(255u, 8u);
    show(1000000u, 10u);
    show(3735928559u, 16u);
    show(UINT32_MAX, 2u);
    return 0;
}

/* examples/types_tour.c - what the integer and floating types look like on THIS machine.
 *
 * The C standard fixes only minimum ranges; the numbers printed here are choices made by the
 * implementation (compiler + ABI). Run it on Linux x86-64, on macOS arm64 and, later, on a
 * Cortex-M target, and compare.
 */
#include <float.h>
#include <limits.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/* _Generic (C11) selects a branch by the TYPE of its first operand, at compile time.
 * It is used here only to make the compiler tell us what type an expression has. */
#define TYPE_NAME(x) _Generic((x),                                       \
    _Bool: "_Bool",                                                      \
    char: "char", signed char: "signed char", unsigned char: "unsigned char", \
    short: "short", unsigned short: "unsigned short",                    \
    int: "int", unsigned int: "unsigned int",                            \
    long: "long", unsigned long: "unsigned long",                        \
    long long: "long long", unsigned long long: "unsigned long long",    \
    float: "float", double: "double", long double: "long double",        \
    default: "something else")

#define SHOW_SIZE(type) printf("  sizeof(%-11s) = %zu\n", #type, sizeof(type))
#define SHOW_TYPE(expr) printf("  %-28s has type %s\n", #expr, TYPE_NAME(expr))

int main(void)
{
    printf("Sizes in bytes (one byte = CHAR_BIT = %d bits):\n", CHAR_BIT);
    SHOW_SIZE(char);
    SHOW_SIZE(short);
    SHOW_SIZE(int);
    SHOW_SIZE(long);
    SHOW_SIZE(long long);
    SHOW_SIZE(void *);
    SHOW_SIZE(size_t);
    SHOW_SIZE(float);
    SHOW_SIZE(double);
    SHOW_SIZE(bool);

    printf("\nRanges from <limits.h> and <stdint.h>:\n");
    printf("  char       %d .. %d  (plain char is %s here)\n", CHAR_MIN, CHAR_MAX,
           CHAR_MIN < 0 ? "signed" : "unsigned");
    printf("  int        %d .. %d\n", INT_MIN, INT_MAX);
    printf("  long       %ld .. %ld\n", LONG_MIN, LONG_MAX);
    printf("  uint32_t   0 .. %lu\n", (unsigned long)UINT32_MAX);
    printf("  int64_t    %lld .. %lld\n", (long long)INT64_MIN, (long long)INT64_MAX);
    printf("  size_t     0 .. %zu\n", SIZE_MAX);

    printf("\nThe type of a literal depends on its value, its base and its suffix:\n");
    SHOW_TYPE(42);
    SHOW_TYPE(42u);
    SHOW_TYPE(42L);
    SHOW_TYPE(2147483648);   /* INT_MAX + 1 where int is 32 bits: too big for int */
    SHOW_TYPE(0x80000000);   /* same value in hex: hex literals may become unsigned */
    SHOW_TYPE(4294967296);
    SHOW_TYPE(3.3);
    SHOW_TYPE(3.3f);
    SHOW_TYPE('a');          /* int in C (char in C++) */
    SHOW_TYPE(1 == 1);       /* comparisons yield int 0 or 1 */
    SHOW_TYPE(sizeof(int));  /* size_t is a typedef for one of the unsigned types */
    SHOW_TYPE((uint8_t)200 + (uint8_t)100); /* small types are promoted to int first */

    printf("\nConsequences:\n");
    printf("  (uint8_t)200 + (uint8_t)100 = %d (computed as int, not wrapped to 8 bits)\n",
           (uint8_t)200 + (uint8_t)100);
    printf("  (uint8_t)300                = %u (conversion to unsigned wraps modulo 256)\n",
           (unsigned)(uint8_t)300);
    printf("  (bool)300                   = %d (conversion to bool asks only: is it nonzero?)\n",
           (bool)300);
    printf("  UINT_MAX + 1u               = %u (unsigned arithmetic wraps, by definition)\n",
           UINT_MAX + 1u);

    printf("\nFloating point:\n");
    printf("  float  keeps %d decimal digits, double keeps %d\n", FLT_DIG, DBL_DIG);
    printf("  0.1 + 0.2 == 0.3 ? %s  (0.1 + 0.2 = %.17f)\n",
           (0.1 + 0.2 == 0.3) ? "yes" : "no", 0.1 + 0.2);
    printf("  16777216.0f + 1.0f  = %.1f (2^24 + 1 is not representable in float)\n",
           (double)(16777216.0f + 1.0f));
    return 0;
}

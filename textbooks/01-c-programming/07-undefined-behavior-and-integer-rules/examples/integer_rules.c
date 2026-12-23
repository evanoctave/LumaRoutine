/*
 * integer_rules.c - promotions and conversions, using only defined behaviour.
 *
 * TYPE_NAME() asks the compiler which type an expression has, so the table is
 * produced by your own compiler rather than copied from a book. The operand of
 * _Generic is not evaluated.
 */
#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define TYPE_NAME(x) _Generic((x),                      \
    _Bool: "_Bool", char: "char",                       \
    signed char: "signed char",                         \
    unsigned char: "unsigned char",                     \
    short: "short", unsigned short: "unsigned short",   \
    int: "int", unsigned int: "unsigned int",           \
    long: "long", unsigned long: "unsigned long",       \
    long long: "long long",                             \
    unsigned long long: "unsigned long long")

#define SHOW(expr) printf("  %-22s -> %s\n", #expr, TYPE_NAME(expr))

int main(void)
{
    uint8_t a = 200, b = 100;
    uint16_t h = 50000;
    int i = -1;
    unsigned u = 1;
    long l = -1;
    char c = 'x';

    printf("result types on this target (int %zu, long %zu bytes):\n",
           sizeof(int), sizeof(long));
    SHOW(c);
    SHOW(+c);
    SHOW(a + b);
    SHOW(h * h);
    SHOW(a << 1);
    SHOW(~a);
    SHOW(i + u);
    SHOW(l + u);
    SHOW(u + 1ULL);

    printf("\npromotion: arithmetic on narrow types happens in int\n");
    printf("  a + b            = %d\n", a + b);
    printf("  (uint8_t)(a + b) = %d\n", (uint8_t)(a + b));
    printf("  ~a               = %d (0x%08X)\n", ~a, (unsigned)~a);
    printf("  (uint8_t)~a      = %d\n", (uint8_t)~a);
    printf("  h * 2u           = %u\n", h * 2u);

    printf("\nusual arithmetic conversions: int meets unsigned int\n");
    printf("  (unsigned)i            = %u\n", (unsigned)i);
    printf("  (unsigned)i < u        = %d   <- what `i < u` really computes\n",
           (unsigned)i < u);
    printf("  i < (int)u             = %d   <- what the author meant\n",
           i < (int)u);

    printf("\nwidening must happen before the multiplication\n");
    uint32_t hz = 180000000u;
    uint32_t ms = 1000u;
    printf("  (uint64_t)(hz * ms) / 1000 = %llu\n",
           (unsigned long long)(uint64_t)(hz * ms) / 1000u);
    printf("  (uint64_t)hz * ms / 1000   = %llu\n",
           (unsigned long long)((uint64_t)hz * ms / 1000u));

    printf("\nimplementation-defined choices made by this compiler\n");
    printf("  plain char is %s\n", CHAR_MIN < 0 ? "signed" : "unsigned");
    printf("  -8 >> 1          = %d\n", -8 >> 1);
    printf("  (int8_t)200      = %d\n", (int8_t)a);
    return 0;
}

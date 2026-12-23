/* examples/operators.c - precedence traps, short-circuit evaluation, comma and sizeof.
 *
 * Every "trap" below is written with explicit parentheses showing how the compiler groups the
 * unparenthesised form, so this file compiles without warnings. The unparenthesised originals
 * are in diagnostics/bug_precedence.c, where the point is to read the compiler's complaint.
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#define STATUS_READY 0x04u /* bit 2 of a status byte */

static unsigned calls; /* how many times sensor_ok() actually ran */

static bool sensor_ok(void)
{
    calls++;
    return true;
}

int main(void)
{
    uint8_t status = 0x01u; /* READY bit is clear */

    printf("Precedence: == binds tighter than &\n");
    /* "status & STATUS_READY == 0" is parsed as the first line; the second is what was meant. */
    printf("  status & (STATUS_READY == 0) = %d   <- what the compiler does\n",
           status & (STATUS_READY == 0));
    printf("  (status & STATUS_READY) == 0 = %d   <- what the author meant\n",
           (status & STATUS_READY) == 0);

    printf("Precedence: + binds tighter than <<\n");
    unsigned n = 3;
    /* "1u << n + 1" is 1u << (n + 1), not (1u << n) + 1. */
    printf("  1u << (n + 1) = %u,  (1u << n) + 1 = %u\n", 1u << (n + 1), (1u << n) + 1);

    printf("Shifts and division on integers\n");
    printf("  1u << 31 = 0x%X (well defined: unsigned)\n", 1u << 31);
    printf("  0xF0u >> 4 = 0x%X\n", 0xF0u >> 4);
    printf("  -7 / 2 = %d, -7 %% 2 = %d (division truncates toward zero)\n", -7 / 2, -7 % 2);
    printf("  7 / 2 = %d, 7 / 2.0 = %.1f (one double operand makes it floating)\n", 7 / 2, 7 / 2.0);

    printf("Short-circuit evaluation\n");
    unsigned den = 0;
    unsigned num = 10;
    /* The right operand of && is evaluated only if the left one is true, so there is no
     * division by zero here. With & instead of &&, both sides would always be evaluated. */
    if (den != 0 && num / den > 2) {
        printf("  ratio is large\n");
    } else {
        printf("  guard worked: num / den was never evaluated\n");
    }
    bool cached = true;
    if (cached || sensor_ok()) { /* left side true: sensor_ok() is not called */
        printf("  cached || sensor_ok(): sensor_ok ran %u time(s)\n", calls);
    }
    if (!cached || sensor_ok()) { /* left side false: now it must be called */
        printf("  !cached || sensor_ok(): sensor_ok ran %u time(s)\n", calls);
    }

    printf("Comma operator\n");
    int lo;
    int hi;
    /* In a for header the commas ARE the operator: evaluate left, discard, evaluate right. */
    for (lo = 0, hi = 9; lo < hi; lo++, hi--) {
        /* walk inward from both ends */
    }
    printf("  loop met at lo=%d hi=%d\n", lo, hi);
    int count = 4;
    int twice = (count++, count * 2); /* value of the whole expression is the right operand */
    printf("  (count++, count * 2) = %d\n", twice);

    printf("sizeof\n");
    uint32_t reading = 0;
    printf("  sizeof reading = %zu, sizeof(uint32_t) = %zu, sizeof(uint64_t) = %zu\n",
           sizeof reading, sizeof(uint32_t), sizeof(uint64_t));
    /* The operand of sizeof is not evaluated: only its type matters. */
    size_t s = sizeof(sensor_ok());
    printf("  sizeof(sensor_ok()) = %zu and sensor_ok still ran %u time(s)\n", s, calls);
    return 0;
}

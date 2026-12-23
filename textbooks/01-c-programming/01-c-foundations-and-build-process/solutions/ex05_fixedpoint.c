/* solutions/ex05_fixedpoint.c - exercise 5: signed rounding division and a temperature
 * conversion in hundredths of a degree, with a self-test. Exit status 0 = all checks passed.
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>

/* Round num / den to the nearest integer, halves away from zero. Requires den > 0 and
 * |num| <= INT32_MAX - den / 2 so that the adjustment cannot overflow.
 *
 * C integer division truncates toward zero, so adding den/2 only rounds correctly for
 * non-negative numerators; a negative numerator needs den/2 SUBTRACTED. */
static int32_t div_round_nearest(int32_t num, int32_t den)
{
    int32_t half = den / 2;
    return (num >= 0) ? (num + half) / den : (num - half) / den;
}

/* Hundredths of a degree Celsius to hundredths of a degree Fahrenheit: F = C * 9 / 5 + 32.
 * Valid for |centi_c| <= 100 000 000 (one million degrees): 9e8 + 2 fits in int32_t. */
static int32_t centi_c_to_centi_f(int32_t centi_c)
{
    return div_round_nearest(centi_c * 9, 5) + 3200;
}

static unsigned failures;

static void check(const char *what, int32_t got, int32_t want)
{
    if (got != want) {
        failures++;
        printf("FAIL %s: got %" PRId32 ", want %" PRId32 "\n", what, got, want);
    }
}

int main(void)
{
    check("5/2", div_round_nearest(5, 2), 3);
    check("-5/2", div_round_nearest(-5, 2), -3);
    check("7/2", div_round_nearest(7, 2), 4);
    check("-7/2", div_round_nearest(-7, 2), -4);
    check("1/3", div_round_nearest(1, 3), 0);
    check("2/3", div_round_nearest(2, 3), 1);
    check("-2/3", div_round_nearest(-2, 3), -1);
    check("0/7", div_round_nearest(0, 7), 0);

    check("0.00 C", centi_c_to_centi_f(0), 3200);
    check("100.00 C", centi_c_to_centi_f(10000), 21200);
    check("-40.00 C", centi_c_to_centi_f(-4000), -4000);
    check("37.00 C", centi_c_to_centi_f(3700), 9860);
    check("0.01 C", centi_c_to_centi_f(1), 3202);    /*  1.8 ->  2 */
    check("-0.01 C", centi_c_to_centi_f(-1), 3198);  /* -1.8 -> -2 */
    check("0.03 C", centi_c_to_centi_f(3), 3205);    /*  5.4 ->  5 */
    check("-0.03 C", centi_c_to_centi_f(-3), 3195);  /* -5.4 -> -5 */
    check("-273.15 C", centi_c_to_centi_f(-27315), -45967);

    int32_t f = centi_c_to_centi_f(-27315);
    /* Printing a signed fixed-point value: sign, whole part and fraction are printed
     * separately, because -0.50 has whole part 0 and "%d" of 0 would lose the sign. */
    printf("-273.15 C = %s%" PRId32 ".%02" PRId32 " F\n", f < 0 ? "-" : "",
           (f < 0 ? -f : f) / 100, (f < 0 ? -f : f) % 100);
    printf("%s\n", failures == 0 ? "ex05: all checks passed" : "ex05: FAILED");
    return failures == 0 ? 0 : 1;
}

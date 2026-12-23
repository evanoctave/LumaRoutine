/* Q15 and Q16.16 fixed point with explicit rounding and saturation. */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>

/* floor(v / 2^n) without relying on >> of a negative value (C11 6.5.7p5). */
static int64_t asr64(int64_t v, unsigned n)
{
    return v < 0 ? ~(~v >> n) : v >> n;
}

static int16_t sat16(int64_t v)
{
    if (v > INT16_MAX) {
        return INT16_MAX;
    }
    return v < INT16_MIN ? INT16_MIN : (int16_t)v;
}

static int16_t q15_add(int16_t a, int16_t b)
{
    return sat16((int64_t)a + b);
}

static int16_t q15_mul(int16_t a, int16_t b)
{
    int32_t product = (int32_t)a * b;              /* Q30 */
    return sat16(asr64((int64_t)product + (1 << 14), 15));
}

/* 12-bit ADC code to volts in Q16.16, reference 3.3 V, rounded to nearest. */
static uint32_t adc_to_volts_q16(uint16_t code)
{
    const uint32_t vref_q16 = 216269u;             /* round(3.3 * 65536) */
    return (uint32_t)(((uint64_t)code * vref_q16 + 4095u / 2u) / 4095u);
}

static void show(const char *what, int16_t q)
{
    printf("%-14s raw %6d  = %9.6f\n", what, q, q / 32768.0);
}

int main(void)
{
    const int16_t half = 16384, three_quarters = 24576, minus_one = INT16_MIN;

    show("0.75 * 0.5", q15_mul(three_quarters, half));
    show("-1 * -1", q15_mul(minus_one, minus_one));
    show("0.75 + 0.5", q15_add(three_quarters, half));
    show("-0.75 * 0.5", q15_mul((int16_t)-24576, half));

    uint32_t v = adc_to_volts_q16(2048u);
    uint32_t whole = v >> 16;
    uint32_t milli = (uint32_t)(((uint64_t)(v & 0xFFFFu) * 1000u) >> 16);
    printf("ADC 2048 -> Q16.16 0x%08" PRIX32 " = %" PRIu32 ".%03" PRIu32 " V\n",
           v, whole, milli);
    return 0;
}

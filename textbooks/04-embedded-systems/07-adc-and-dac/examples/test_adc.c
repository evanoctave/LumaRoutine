/* Tests for the model, the integer conversions and the thermistor code. */
#include "adc_model.h"
#include "convert.h"
#include "thermistor.h"

#include <math.h>
#include <stdio.h>

static int checks, failures;

#define CHECK(cond)                                                      \
    do {                                                                 \
        checks++;                                                        \
        if (!(cond)) {                                                   \
            failures++;                                                  \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);       \
        }                                                                \
    } while (0)

static void test_model(void)
{
    adc_model adc;
    adc_model_init(&adc, 12, 3.3, 1);
    CHECK(adc_convert(&adc, -0.5) == 0u);
    CHECK(adc_convert(&adc, 0.0) == 0u);
    CHECK(adc_convert(&adc, 1.65) == 2048u);
    CHECK(adc_convert(&adc, 3.3) == 4095u); /* clamps, never 4096 */
    adc.offset_lsb = 3.0;
    CHECK(adc_convert(&adc, 1.65) == 2051u);
}

static void test_convert(void)
{
    CHECK(counts_to_mv(0, 3300, 12) == 0u);
    CHECK(counts_to_mv(2048, 3300, 12) == 1650u);
    CHECK(counts_to_mv(4095, 3300, 12) == 3299u);
    CHECK(counts_to_mv(65535, 65535, 16) == 65534u); /* no 32-bit overflow */
    CHECK(supply_mv_from_ref(1500, 1500, 3300) == 3300u);
    CHECK(supply_mv_from_ref(1500, 1650, 3300) == 3000u);
    CHECK(supply_mv_from_ref(1500, 0, 3300) == 0u);
    CHECK(two_point(150, 100, 0, 200, 1000) == 500);
    CHECK(two_point(50, 100, 0, 200, 1000) == -500);
    CHECK(two_point(1, 0, 0, 2, -1) == -1);      /* -0.5 rounds away */
    CHECK(two_point(150, 200, 1000, 100, 0) == 500); /* points swapped */

    uint16_t s[16];
    for (int i = 0; i < 16; i++) {
        s[i] = (uint16_t)(100 + (i & 1)); /* mean 100.5 */
    }
    CHECK(oversample_decimate(s, 2) == 402u); /* 100.5 * 4 */
    CHECK(oversample_decimate(s, 0) == 100u);
}

static void test_iir(void)
{
    iir1 f;
    iir1_init(&f, 4);
    CHECK(iir1_step(&f, 1000) == 1000); /* primed */
    int32_t y = 0;
    for (int i = 0; i < 400; i++) {
        y = iir1_step(&f, 1005);
    }
    CHECK(y >= 1004); /* a step smaller than 2^k still gets through */
}

static void test_thermistor(void)
{
    CHECK(fabs(ntc_resistance(2048, 12, 10000.0) - 10000.0) < 1e-6);
    CHECK(fabs(ntc_beta_c(10000.0, 10000.0, 3950.0) - 25.0) < 1e-9);
    int32_t lut[NTC_LUT_LEN];
    ntc_lut_build(lut, 10000.0, 10000.0, 3950.0);
    CHECK(ntc_lut_mc(lut, 2048, 12) == 25000);
    for (uint32_t code = 1; code < 4096u; code++) {
        CHECK(ntc_lut_mc(lut, code, 12) <= ntc_lut_mc(lut, code - 1u, 12));
    }
}

int main(void)
{
    test_model();
    test_convert();
    test_iir();
    test_thermistor();
    printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}

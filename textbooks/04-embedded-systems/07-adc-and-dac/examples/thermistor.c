#include "thermistor.h"

#include <math.h>

#define KELVIN 273.15

double ntc_resistance(double code, unsigned bits, double r_fixed)
{
    double full = (double)(1UL << bits);
    return r_fixed * code / (full - code); /* the supply voltage cancels */
}

double ntc_beta_c(double r, double r25, double beta)
{
    return 1.0 / (1.0 / (KELVIN + 25.0) + log(r / r25) / beta) - KELVIN;
}

double ntc_steinhart_c(double r, double a, double b, double c)
{
    double l = log(r);
    return 1.0 / (a + b * l + c * l * l * l) - KELVIN;
}

void ntc_lut_build(int32_t lut[NTC_LUT_LEN], double r_fixed, double r25,
                   double beta)
{
    for (unsigned i = 0; i < NTC_LUT_LEN; i++) {
        double frac = (double)i / (NTC_LUT_LEN - 1u);
        /* Codes 0 and full scale mean short and open: keep log() finite. */
        frac = fmin(fmax(frac, 0.002), 0.998);
        double r = r_fixed * frac / (1.0 - frac);
        lut[i] = (int32_t)lround(1000.0 * ntc_beta_c(r, r25, beta));
    }
}

int32_t ntc_lut_mc(const int32_t lut[NTC_LUT_LEN], uint32_t code,
                   unsigned bits)
{
    unsigned shift = bits - 6u;
    uint32_t i = code >> shift;
    if (i >= NTC_LUT_LEN - 1u) {
        return lut[NTC_LUT_LEN - 1u];
    }
    int32_t step = (int32_t)1 << shift;
    int32_t frac = (int32_t)(code & (uint32_t)(step - 1));
    int64_t delta = (int64_t)(lut[i + 1u] - lut[i]) * frac;
    return lut[i] + (int32_t)(delta / step);
}

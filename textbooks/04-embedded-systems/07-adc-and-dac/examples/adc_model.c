#include "adc_model.h"

#include <math.h>

#define PI 3.14159265358979323846

double adc_uniform(uint64_t *state)
{
    /* xorshift64: not cryptographic, but identical on every platform. */
    uint64_t x = *state;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    *state = x;
    return ((double)(x >> 11) + 0.5) / 9007199254740992.0;
}

static double gauss(uint64_t *state)
{
    double r = sqrt(-2.0 * log(adc_uniform(state)));
    return r * cos(2.0 * PI * adc_uniform(state));
}

void adc_model_init(adc_model *m, unsigned bits, double vref, uint64_t seed)
{
    *m = (adc_model){.bits = bits, .vref = vref, .gain = 1.0,
                     .rng = seed ? seed : 1u};
}

double adc_lsb(const adc_model *m)
{
    return m->vref / (double)(1UL << m->bits);
}

uint32_t adc_convert(adc_model *m, double volts)
{
    double full = (double)(1UL << m->bits);
    double x = volts / adc_lsb(m);
    double y = x * m->gain + m->offset_lsb + m->bow_lsb * sin(PI * x / full);

    if (m->noise_rms_lsb > 0.0) {
        y += m->noise_rms_lsb * gauss(&m->rng);
    }
    double code = floor(y + 0.5);
    if (code < 0.0) {
        return 0u;
    }
    if (code > full - 1.0) {
        return (uint32_t)(full - 1.0);
    }
    return (uint32_t)code;
}

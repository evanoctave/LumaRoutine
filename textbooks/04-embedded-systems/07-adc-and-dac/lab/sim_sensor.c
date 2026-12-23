#include "sim_sensor.h"

#include <math.h>

#define VREFINT_V 1.21

static double uniform(uint64_t *state)
{
    uint64_t x = *state;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    *state = x;
    return ((double)(x >> 11) + 0.5) / 9007199254740992.0;
}

static uint16_t convert(sim_sensor *s, double volts)
{
    double r = sqrt(-2.0 * log(uniform(&s->rng)));
    double g = r * cos(6.283185307179586 * uniform(&s->rng));
    double code = floor(volts / s->vdda * 4096.0 + g * s->noise_lsb + 0.5);
    code = code < 0.0 ? 0.0 : (code > 4095.0 ? 4095.0 : code);
    return (uint16_t)code;
}

void sim_init(sim_sensor *s, uint64_t seed)
{
    *s = (sim_sensor){.vdda = 3.3, .offset_v = 0.012, .gain = 1.02,
                      .noise_lsb = 1.5, .rng = seed ? seed : 1u};
}

void sim_block(sim_sensor *s, uint16_t *out, unsigned n)
{
    for (unsigned i = 0; i < n; i++) {
        double v = s->vdda / 2.0 + s->current_a * 0.25 * s->gain + s->offset_v;
        uint16_t code = convert(s, v);
        s->count++;
        if (s->spike_every && s->count % s->spike_every == 0u) {
            code = code > 2048u ? (uint16_t)(code - 1500u)
                                : (uint16_t)(code + 1500u);
        }
        out[i] = code;
    }
}

uint16_t sim_vrefint(sim_sensor *s)
{
    return convert(s, VREFINT_V);
}

uint16_t sim_vrefint_cal(void)
{
    return (uint16_t)floor(VREFINT_V / 3.3 * 4096.0 + 0.5);
}

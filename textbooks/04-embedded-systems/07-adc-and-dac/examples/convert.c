#include "convert.h"

uint32_t counts_to_mv(uint32_t raw, uint32_t vref_mv, unsigned bits)
{
    /* Multiply first: dividing first would throw away the fraction. */
    uint32_t half = 1u << (bits - 1u);
    return (raw * vref_mv + half) >> bits;
}

uint32_t supply_mv_from_ref(uint16_t cal, uint16_t raw, uint32_t cal_mv)
{
    if (raw == 0u) {
        return 0u;
    }
    return (uint32_t)(((uint64_t)cal * cal_mv + raw / 2u) / raw);
}

/* Division that rounds to nearest, halves away from zero, for either sign. */
static int64_t div_round(int64_t num, int64_t den)
{
    if (den < 0) {
        num = -num;
        den = -den;
    }
    return (num >= 0 ? num + den / 2 : num - den / 2) / den;
}

int32_t two_point(int32_t x, int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
    int64_t num = ((int64_t)x - x1) * ((int64_t)y2 - y1);
    return (int32_t)(y1 + div_round(num, (int64_t)x2 - x1));
}

uint32_t oversample_decimate(const uint16_t *samples, unsigned extra)
{
    uint32_t n = 1u << (2u * extra);
    uint32_t sum = 0u;
    for (uint32_t i = 0; i < n; i++) {
        sum += samples[i];
    }
    uint32_t half = extra ? 1u << (extra - 1u) : 0u;
    return (sum + half) >> extra;
}

void iir1_init(iir1 *f, unsigned k)
{
    *f = (iir1){.acc = 0, .k = k, .primed = false};
}

int32_t iir1_step(iir1 *f, int32_t x)
{
    int32_t scale = (int32_t)1 << f->k;
    if (!f->primed) {
        /* Start at the first sample instead of crawling up from zero. */
        f->acc = x * scale;
        f->primed = true;
    } else {
        f->acc += x - f->acc / scale;
    }
    return f->acc / scale;
}

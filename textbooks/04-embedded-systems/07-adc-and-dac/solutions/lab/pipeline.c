/* Reference solution for the tb-4-07 lab. */
#include "pipeline.h"

#define FILTER_SCALE ((int32_t)1 << PL_FILTER_SHIFT)

/* Round to nearest, halves away from zero; den must be positive. */
static int64_t div_round(int64_t num, int64_t den)
{
    return (num >= 0 ? num + den / 2 : num - den / 2) / den;
}

uint32_t pl_block_code14(const uint16_t s[PL_BLOCK])
{
    uint32_t sum = 0, lo = UINT32_MAX, hi = 0;

    for (uint32_t i = 0; i < PL_BLOCK; i++) {
        uint32_t v = s[i];
        sum += v;
        lo = v < lo ? v : lo;
        hi = v > hi ? v : hi;
    }
    /* Fourteen survivors; multiply by 4 before dividing to keep 2 bits. */
    uint32_t n = PL_BLOCK - 2u;
    return ((sum - lo - hi) * 4u + n / 2u) / n;
}

uint32_t pl_vdda_mv(uint16_t vrefint_cal, uint16_t vrefint_raw)
{
    if (vrefint_raw == 0u) {
        return 0u;
    }
    return ((uint32_t)vrefint_cal * PL_VREF_CAL_MV + vrefint_raw / 2u)
           / vrefint_raw;
}

int32_t pl_sense_uv(uint32_t code14, uint32_t vdda_mv)
{
    /* The product needs more than 32 bits: 8192 * 3600 * 1000. */
    int64_t num = ((int64_t)code14 - 8192) * (int64_t)vdda_mv * 1000;
    return (int32_t)div_round(num, 16384);
}

int32_t pl_current_ma(const pl_cal *cal, int32_t uv)
{
    int64_t den = (int64_t)cal->uv2 - cal->uv1;
    int64_t num = ((int64_t)uv - cal->uv1) * ((int64_t)cal->ma2 - cal->ma1);

    if (den == 0) {
        return 0; /* an unusable calibration must not divide by zero */
    }
    if (den < 0) {
        den = -den;
        num = -num;
    }
    return (int32_t)(cal->ma1 + div_round(num, den));
}

void pl_init(pl_state *s, uint16_t vrefint_cal, pl_cal cal)
{
    *s = (pl_state){.vrefint_cal = vrefint_cal, .cal = cal};
}

int32_t pl_process(pl_state *s, const uint16_t sense[PL_BLOCK],
                   uint16_t vrefint_raw)
{
    uint32_t vdda = pl_vdda_mv(s->vrefint_cal, vrefint_raw);

    if (vdda == 0u) {
        return s->acc / FILTER_SCALE;
    }
    int32_t ma = pl_current_ma(&s->cal,
                               pl_sense_uv(pl_block_code14(sense), vdda));
    if (!s->primed) {
        s->acc = ma * FILTER_SCALE;
        s->primed = true;
    } else {
        s->acc += ma - s->acc / FILTER_SCALE;
    }
    int32_t y = s->acc / FILTER_SCALE;

    if (y > PL_TRIP_MA) {
        s->alarm = true;
    } else if (y < PL_CLEAR_MA) {
        s->alarm = false;
    }
    return y;
}

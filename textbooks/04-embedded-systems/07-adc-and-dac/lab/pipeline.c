/* TODO(lab): implement every function. Integer arithmetic only.
 * These stubs compile so that you can run `make test` from the start. */
#include "pipeline.h"

uint32_t pl_block_code14(const uint16_t s[PL_BLOCK])
{
    (void)s; /* TODO(lab) */
    return 0u;
}

uint32_t pl_vdda_mv(uint16_t vrefint_cal, uint16_t vrefint_raw)
{
    (void)vrefint_cal; /* TODO(lab) */
    (void)vrefint_raw;
    return 0u;
}

int32_t pl_sense_uv(uint32_t code14, uint32_t vdda_mv)
{
    (void)code14; /* TODO(lab) */
    (void)vdda_mv;
    return 0;
}

int32_t pl_current_ma(const pl_cal *cal, int32_t uv)
{
    (void)cal; /* TODO(lab) */
    (void)uv;
    return 0;
}

void pl_init(pl_state *s, uint16_t vrefint_cal, pl_cal cal)
{
    /* TODO(lab): initialise every member. */
    *s = (pl_state){0};
    (void)vrefint_cal;
    (void)cal;
}

int32_t pl_process(pl_state *s, const uint16_t sense[PL_BLOCK],
                   uint16_t vrefint_raw)
{
    (void)s; /* TODO(lab) */
    (void)sense;
    (void)vrefint_raw;
    return 0;
}

#include "pwmplan.h"

uint32_t pp_timer_clock_hz(uint32_t hclk_hz, unsigned apb_div, bool timpre)
{
    if (apb_div != 1u && apb_div != 2u && apb_div != 4u && apb_div != 8u && apb_div != 16u) {
        return 0u;
    }
    uint32_t pclk = hclk_hz / apb_div;
    if (timpre) {
        return (apb_div <= 4u) ? hclk_hz : 4u * pclk;
    }
    return (apb_div == 1u) ? pclk : 2u * pclk;
}

bool pp_plan(const pp_request_t *req, pp_plan_t *out)
{
    if (req->timer_clk_hz == 0u || req->timer_clk_hz > 180000000u || req->target_mhz == 0u
        || req->target_mhz > 1000000000000u
        || (req->counter_bits != 16u && req->counter_bits != 32u)) {
        return false;
    }
    const uint64_t clk_m = (uint64_t)req->timer_clk_hz * 1000u;
    const uint64_t arr_max = (req->counter_bits == 16u) ? 0xFFFFu : 0xFFFFFFFFu;
    const uint64_t mult = (req->align == PP_CENTER) ? 2u : 1u;
    const uint64_t offs = (req->align == PP_CENTER) ? 0u : 1u;   /* period = mult*(arr+offs) */
    const uint64_t min_arr = (req->min_steps > 2u) ? req->min_steps - 1u : 1u;
    if (min_arr > arr_max) {
        return false;
    }
    const uint64_t quot = clk_m / req->target_mhz;                /* ideal ticks, floor */
    uint64_t best = UINT64_MAX;
    pp_plan_t plan = {0};

    for (uint64_t psc = 0u; psc <= 0xFFFFu && best != 0u; psc++) {
        const uint64_t unit = (psc + 1u) * mult;
        /* For one psc the residual is V-shaped in arr: only the neighbours of the ideal
         * period (after clamping to the legal range) can be best. */
        for (uint64_t c = quot / unit; c <= quot / unit + 1u; c++) {
            uint64_t arr = (c > offs) ? c - offs : 0u;
            arr = arr > arr_max ? arr_max : arr;
            arr = arr < min_arr ? min_arr : arr;
            const uint64_t ticks = unit * (arr + offs);
            if (ticks > 2u * quot + 2u) {
                continue;        /* far too slow; also keeps the product below in range */
            }
            const uint64_t product = req->target_mhz * ticks;
            const uint64_t residual = product > clk_m ? product - clk_m : clk_m - product;
            if (residual < best) {
                best = residual;
                plan.psc = (uint16_t)psc;
                plan.arr = (uint32_t)arr;
                plan.actual_mhz = (clk_m + ticks / 2u) / ticks;
                plan.steps = arr + 1u;
            }
        }
    }
    if (best > clk_m / 100u) {
        return false;
    }
    *out = plan;
    return true;
}

uint32_t pp_duty_to_ccr(uint32_t arr, uint32_t duty_centipct, pp_align_t align)
{
    const uint64_t d = duty_centipct > 10000u ? 10000u : duty_centipct;
    const uint64_t span = (uint64_t)arr + (align == PP_EDGE ? 1u : 0u);
    return (uint32_t)((d * span + 5000u) / 10000u);
}

uint64_t pp_pulse_to_ccr(uint32_t timer_clk_hz, uint16_t psc, uint64_t pulse_ns)
{
    const uint64_t div = ((uint64_t)psc + 1u) * 1000000000u;
    return (pulse_ns * timer_clk_hz + div / 2u) / div;            /* <= 3.6e18 */
}

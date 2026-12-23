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
    uint64_t best_err = UINT64_MAX;
    pp_plan_t best = {0};

    for (uint64_t psc = 0u; psc <= 0xFFFFu && best_err != 0u; psc++) {
        const uint64_t unit = (psc + 1u) * mult;
        const uint64_t ideal = clk_m / req->target_mhz / unit;    /* floor of arr+offs */
        /* The best arr for this psc is next to the ideal; clamp to the legal range. */
        for (uint64_t c = ideal; c <= ideal + 1u; c++) {
            uint64_t min_arr = (req->min_steps > 2u) ? req->min_steps - 1u : 1u;
            if (min_arr > arr_max) {
                return false;
            }
            uint64_t arr = (c > offs) ? c - offs : 0u;
            if (arr > arr_max) {
                arr = arr_max;
            }
            if (arr < min_arr) {
                arr = min_arr;
            }
            const uint64_t ticks = unit * (arr + offs);           /* <= 2^49 */
            const uint64_t actual = (clk_m + ticks / 2u) / ticks;
            const uint64_t err = actual > req->target_mhz ? actual - req->target_mhz
                                                          : req->target_mhz - actual;
            /* Rounding to mHz can make several arr values tie: prefer the smallest. */
            if (err < best_err) {
                uint64_t a = arr;
                while (a > min_arr) {
                    const uint64_t t = unit * (a - 1u + offs);
                    if ((clk_m + t / 2u) / t != actual) {
                        break;
                    }
                    a--;
                }
                best_err = err;
                best.psc = (uint16_t)psc;
                best.arr = (uint32_t)a;
                best.actual_mhz = actual;
                best.steps = a + 1u;
            }
        }
    }
    if (best_err == UINT64_MAX || best_err > req->target_mhz / 100u) {
        return false;
    }
    *out = best;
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

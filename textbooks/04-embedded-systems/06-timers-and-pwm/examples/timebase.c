#include "timebase.h"

bool timebase_first_fit(uint32_t timer_clk_hz, uint32_t target_hz, uint32_t arr_max,
                        timebase_t *out)
{
    if (timer_clk_hz == 0u || target_hz == 0u || out == 0) {
        return false;
    }
    for (uint32_t psc = 0u; psc <= 0xFFFFu; psc++) {
        /* 64-bit: (psc+1) * target_hz overflows 32 bits long before the loop ends. */
        uint64_t div = (uint64_t)(psc + 1u) * target_hz;
        uint64_t counts = (timer_clk_hz + div / 2u) / div;    /* rounded arr+1 */
        if (counts < 2u) {
            return false;    /* target too fast: ARR = 0 stops the counter */
        }
        if (counts - 1u <= arr_max) {
            out->psc = (uint16_t)psc;
            out->arr = (uint32_t)(counts - 1u);
            out->actual_hz = (double)timer_clk_hz / ((double)(psc + 1u) * (double)counts);
            out->error_ppm = (out->actual_hz - target_hz) / target_hz * 1e6;
            return true;
        }
    }
    return false;            /* target too slow even with the largest prescaler */
}

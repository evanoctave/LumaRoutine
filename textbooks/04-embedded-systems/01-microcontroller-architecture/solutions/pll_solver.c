/* Solution to exercise 11: search for main-PLL settings that produce a wanted SYSCLK.
 *
 * Constraints (RM0390, RCC_PLLCFGR description; same numbers as lab/clocktree.h):
 *   2 <= PLLM <= 63, 50 <= PLLN <= 432, PLLP in {2,4,6,8}, 2 <= PLLQ <= 15
 *   1 MHz <= f_in / PLLM <= 2 MHz        100 MHz <= f_in * PLLN / PLLM <= 432 MHz
 * The search space is 62 * 383 * 4 points, so brute force is the right tool: it is obviously
 * correct, and it runs once at design time on a host, not on the microcontroller.
 */
#include "ex_solutions.h"

#include <stddef.h>

#define VCO_IN_MIN   1000000u
#define VCO_IN_MAX   2000000u
#define VCO_OUT_MIN  100000000u
#define VCO_OUT_MAX  432000000u
#define USB_HZ       48000000u

/* Is a/b > c/d ? Compared by cross-multiplication so that 25 MHz / 13 needs no rounding. */
static bool ratio_greater(uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    return (uint64_t)a * d > (uint64_t)c * b;
}

bool pll_solve(uint32_t src_hz, uint32_t sysclk_hz, bool need_48mhz, pll_cfg_t *out)
{
    if (out == NULL || src_hz == 0u || sysclk_hz == 0u) {
        return false;
    }
    bool      found = false;
    pll_cfg_t best = { 0u, 0u, 0u, 0u, 0u };

    for (uint32_t m = 2u; m <= 63u; m++) {
        /* VCO input range, kept exact: VCO_IN_MIN * m <= src <= VCO_IN_MAX * m. */
        if ((uint64_t)src_hz < (uint64_t)VCO_IN_MIN * m || (uint64_t)src_hz > (uint64_t)VCO_IN_MAX * m) {
            continue;
        }
        for (uint32_t n = 50u; n <= 432u; n++) {
            uint64_t num = (uint64_t)src_hz * n;          /* VCO = num / m */
            if (num % m != 0u) {
                continue;                                 /* VCO must be a whole number of Hz */
            }
            uint64_t vco = num / m;
            if (vco < VCO_OUT_MIN || vco > VCO_OUT_MAX) {
                continue;
            }
            for (uint32_t p = 2u; p <= 8u; p += 2u) {
                if (vco != (uint64_t)sysclk_hz * p) {
                    continue;
                }
                uint32_t q = 0u;
                if (need_48mhz) {
                    if (vco % USB_HZ != 0u) {
                        continue;
                    }
                    q = (uint32_t)(vco / USB_HZ);
                } else {
                    q = (uint32_t)((vco + USB_HZ - 1u) / USB_HZ);   /* smallest q with vco/q <= 48 MHz */
                }
                if (q < 2u) {
                    q = 2u;
                }
                if (q > 15u) {
                    continue;
                }
                /* Preference: highest VCO input (least jitter), then lowest VCO output. */
                bool better = !found
                           || ratio_greater(src_hz, m, src_hz, best.pllm)
                           || (m == best.pllm && (uint32_t)vco < best.vco_hz);
                if (better) {
                    best.pllm = m;
                    best.plln = n;
                    best.pllp = p;
                    best.pllq = q;
                    best.vco_hz = (uint32_t)vco;
                    found = true;
                }
            }
        }
    }
    if (found) {
        *out = best;
    }
    return found;
}

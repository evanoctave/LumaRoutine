/* Lab 4.01, Part B - YOUR implementation of the clock-tree model declared in clocktree.h.
 *
 * Every function below is a stub that compiles and fails its tests. Replace each body.
 * Sources you need: third_party/cmsis/device-stm32f4/stm32f446xx.h (field positions) and
 * RM0390 "Reset and clock control (RCC)" (what the fields mean). lab.md states the rules the
 * tests enforce.
 */
#include "clocktree.h"

#include <stddef.h>

clk_status_t clk_decode(const clk_regs_t *regs, uint32_t hse_hz, clk_freqs_t *out)
{
    /* TODO(lab): validate the arguments, decode PLLCFGR and CFGR, fill *out. */
    (void)regs;
    (void)hse_hz;
    (void)out;
    return CLK_ERR_NULL;
}

uint32_t clk_check_limits(const clk_freqs_t *f)
{
    /* TODO(lab): compare against the CLK_*_MIN/MAX constants in clocktree.h. */
    (void)f;
    return 0xFFFFFFFFu;
}

int clk_flash_latency(uint32_t hclk_hz)
{
    /* TODO(lab): 0..5 wait states, -1 above the maximum HCLK. */
    (void)hclk_hz;
    return -2;
}

uint32_t clk_bus_clock(const clk_freqs_t *f, uint32_t addr)
{
    /* TODO(lab): which bus is `addr` on, and which clock feeds that bus? */
    (void)f;
    (void)addr;
    return 0u;
}

uint32_t clk_timer_clock(const clk_freqs_t *f, uint32_t timer_base)
{
    /* TODO(lab): timers do not simply get PCLK. */
    (void)f;
    (void)timer_base;
    return 0u;
}

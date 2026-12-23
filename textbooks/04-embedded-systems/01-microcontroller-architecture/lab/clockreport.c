/* Lab 4.01 - prints what YOUR clocktree.c makes of a few register dumps (`make run`).
 * Complete; you do not need to edit it. Use it to see your numbers while you work.
 *
 *   ./build/clockreport                         the built-in configurations
 *   ./build/clockreport PLLCFGR CFGR DCKCFGR HSE_HZ    your own register dump (hex or decimal)
 */
#include <stdio.h>
#include <stdlib.h>

#include "clocktree.h"

static void report(const char *title, const clk_regs_t *r, uint32_t hse_hz)
{
    clk_freqs_t f;
    printf("%s\n  PLLCFGR=0x%08lX CFGR=0x%08lX DCKCFGR=0x%08lX HSE=%lu Hz\n", title,
           (unsigned long)r->pllcfgr, (unsigned long)r->cfgr, (unsigned long)r->dckcfgr,
           (unsigned long)hse_hz);
    clk_status_t st = clk_decode(r, hse_hz, &f);
    if (st != CLK_OK) {
        printf("  clk_decode failed with status %d\n\n", (int)st);
        return;
    }
    printf("  PLL: source %lu, VCO in %lu, VCO out %lu, P %lu, Q %lu, R %lu\n",
           (unsigned long)f.pll_src_hz, (unsigned long)f.vco_in_hz, (unsigned long)f.vco_out_hz,
           (unsigned long)f.pll_p_hz, (unsigned long)f.pll_q_hz, (unsigned long)f.pll_r_hz);
    printf("  SYSCLK %lu  HCLK %lu  PCLK1 %lu  PCLK2 %lu\n", (unsigned long)f.sysclk_hz,
           (unsigned long)f.hclk_hz, (unsigned long)f.pclk1_hz, (unsigned long)f.pclk2_hz);
    printf("  timers on APB1 %lu, on APB2 %lu\n", (unsigned long)f.tim_apb1_hz,
           (unsigned long)f.tim_apb2_hz);
    printf("  USART2 is clocked at %lu Hz, USART1 at %lu Hz, GPIOA at %lu Hz\n",
           (unsigned long)clk_bus_clock(&f, 0x40004400u),
           (unsigned long)clk_bus_clock(&f, 0x40011000u),
           (unsigned long)clk_bus_clock(&f, 0x40020000u));
    printf("  flash wait states needed: %d   limit mask: 0x%02lX\n\n",
           clk_flash_latency(f.hclk_hz), (unsigned long)clk_check_limits(&f));
}

int main(int argc, char **argv)
{
    if (argc == 5) {
        clk_regs_t r = { (uint32_t)strtoul(argv[1], NULL, 0), (uint32_t)strtoul(argv[2], NULL, 0),
                         (uint32_t)strtoul(argv[3], NULL, 0) };
        report("command line", &r, (uint32_t)strtoul(argv[4], NULL, 0));
        return 0;
    }
    if (argc != 1) {
        fprintf(stderr, "usage: %s [PLLCFGR CFGR DCKCFGR HSE_HZ]\n", argv[0]);
        return 1;
    }
    const clk_regs_t reset  = { 0x24003010u, 0x00000000u, 0u };
    const clk_regs_t pll180 = { 0x28402D04u, 0x0000940Au, 0u };
    const clk_regs_t pll168 = { 0x27405408u, 0x0000940Au, 0u };
    report("after reset", &reset, 0u);
    report("8 MHz HSE, PLL to 180 MHz", &pll180, 8000000u);
    report("8 MHz HSE, PLL to 168 MHz", &pll168, 8000000u);
    return 0;
}

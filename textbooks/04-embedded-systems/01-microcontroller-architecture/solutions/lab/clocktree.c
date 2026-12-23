/* Lab 4.01, Part B - REFERENCE SOLUTION. Read lab.md and try it yourself first.
 *
 * Host-side model of the STM32F446 clock tree. Field positions follow
 * third_party/cmsis/device-stm32f4/stm32f446xx.h; they are repeated as local constants so the
 * file builds on a host without the 1 MB vendor header.
 */
#include "clocktree.h"

#include <stddef.h>

/* RCC_PLLCFGR (stm32f446xx.h: RCC_PLLCFGR_PLLx_Pos / _Msk) */
#define PLLM_POS   0u
#define PLLM_MSK   0x3Fu
#define PLLN_POS   6u
#define PLLN_MSK   0x1FFu
#define PLLP_POS   16u
#define PLLP_MSK   0x3u
#define PLLSRC_BIT (1u << 22)          /* 0 = HSI, 1 = HSE */
#define PLLQ_POS   24u
#define PLLQ_MSK   0xFu
#define PLLR_POS   28u
#define PLLR_MSK   0x7u

/* RCC_CFGR */
#define SWS_POS    2u
#define SWS_MSK    0x3u
#define SWS_HSI    0u
#define SWS_HSE    1u
#define SWS_PLLP   2u
#define SWS_PLLR   3u
#define HPRE_POS   4u
#define HPRE_MSK   0xFu
#define PPRE1_POS  10u
#define PPRE2_POS  13u
#define PPRE_MSK   0x7u

/* RCC_DCKCFGR */
#define TIMPRE_BIT (1u << 24)

static uint32_t field(uint32_t reg, uint32_t pos, uint32_t mask)
{
    return (reg >> pos) & mask;
}

/* HPRE: 0xxx = /1; 1000..1011 = /2,/4,/8,/16; 1100..1111 = /64,/128,/256,/512.
 * There is no /32: the shift jumps from 4 to 6. */
static uint32_t ahb_shift(uint32_t hpre)
{
    static const uint8_t shift[8] = { 1u, 2u, 3u, 4u, 6u, 7u, 8u, 9u };
    return (hpre & 0x8u) != 0u ? shift[hpre & 0x7u] : 0u;
}

/* PPREx: 0xx = /1; 100..111 = /2,/4,/8,/16. */
static uint32_t apb_shift(uint32_t ppre)
{
    return (ppre & 0x4u) != 0u ? (ppre & 0x3u) + 1u : 0u;
}

/* RM0390 "Clocks", timer clock rule.
 *   TIMPRE = 0: prescaler 1 -> TIMCLK = PCLK, otherwise TIMCLK = 2 x PCLK.
 *   TIMPRE = 1: prescaler 1, 2 or 4 -> TIMCLK = HCLK, otherwise TIMCLK = 4 x PCLK. */
static uint32_t timer_clock(uint32_t hclk, uint32_t pclk, uint32_t shift, int timpre)
{
    if (timpre) {
        return shift <= 2u ? hclk : 4u * pclk;
    }
    return shift == 0u ? pclk : 2u * pclk;
}

clk_status_t clk_decode(const clk_regs_t *regs, uint32_t hse_hz, clk_freqs_t *out)
{
    if (regs == NULL || out == NULL) {
        return CLK_ERR_NULL;
    }
    const uint32_t pllm = field(regs->pllcfgr, PLLM_POS, PLLM_MSK);
    const uint32_t plln = field(regs->pllcfgr, PLLN_POS, PLLN_MSK);
    const uint32_t pllp = 2u * (field(regs->pllcfgr, PLLP_POS, PLLP_MSK) + 1u);   /* 2,4,6,8 */
    const uint32_t pllq = field(regs->pllcfgr, PLLQ_POS, PLLQ_MSK);
    const uint32_t pllr = field(regs->pllcfgr, PLLR_POS, PLLR_MSK);
    const int      pll_from_hse = (regs->pllcfgr & PLLSRC_BIT) != 0u;
    const uint32_t sws  = field(regs->cfgr, SWS_POS, SWS_MSK);

    if ((pll_from_hse || sws == SWS_HSE) && hse_hz == 0u) {
        return CLK_ERR_NO_HSE;
    }
    if (pllm == 0u || pllq == 0u || pllr == 0u) {
        return CLK_ERR_BAD_DIVIDER;
    }

    clk_freqs_t f;
    f.pll_src_hz = pll_from_hse ? hse_hz : CLK_HSI_HZ;
    f.vco_in_hz  = f.pll_src_hz / pllm;
    /* Multiply first (in 64 bits: 26 MHz x 432 does not fit in 32), divide last, so that a
     * non-integer vco_in such as 12 MHz / 7 does not lose 75 Hz x PLLN. */
    f.vco_out_hz = (uint32_t)(((uint64_t)f.pll_src_hz * plln) / pllm);
    f.pll_p_hz   = f.vco_out_hz / pllp;
    f.pll_q_hz   = f.vco_out_hz / pllq;
    f.pll_r_hz   = f.vco_out_hz / pllr;

    switch (sws) {
    case SWS_HSI:  f.sysclk_hz = CLK_HSI_HZ; break;
    case SWS_HSE:  f.sysclk_hz = hse_hz;     break;
    case SWS_PLLP: f.sysclk_hz = f.pll_p_hz; break;
    default:       f.sysclk_hz = f.pll_r_hz; break;   /* SWS_PLLR: an F446 speciality */
    }

    const uint32_t s_ahb  = ahb_shift(field(regs->cfgr, HPRE_POS, HPRE_MSK));
    const uint32_t s_apb1 = apb_shift(field(regs->cfgr, PPRE1_POS, PPRE_MSK));
    const uint32_t s_apb2 = apb_shift(field(regs->cfgr, PPRE2_POS, PPRE_MSK));
    const int      timpre = (regs->dckcfgr & TIMPRE_BIT) != 0u;

    f.hclk_hz     = f.sysclk_hz >> s_ahb;
    f.pclk1_hz    = f.hclk_hz >> s_apb1;
    f.pclk2_hz    = f.hclk_hz >> s_apb2;
    f.tim_apb1_hz = timer_clock(f.hclk_hz, f.pclk1_hz, s_apb1, timpre);
    f.tim_apb2_hz = timer_clock(f.hclk_hz, f.pclk2_hz, s_apb2, timpre);

    *out = f;
    return CLK_OK;
}

uint32_t clk_check_limits(const clk_freqs_t *f)
{
    if (f == NULL) {
        return 0u;
    }
    uint32_t mask = 0u;
    if (f->vco_in_hz < CLK_VCO_IN_MIN_HZ || f->vco_in_hz > CLK_VCO_IN_MAX_HZ) {
        mask |= CLK_VIOL_VCO_IN;
    }
    if (f->vco_out_hz < CLK_VCO_OUT_MIN_HZ || f->vco_out_hz > CLK_VCO_OUT_MAX_HZ) {
        mask |= CLK_VIOL_VCO_OUT;
    }
    if (f->sysclk_hz > CLK_SYSCLK_MAX_HZ) { mask |= CLK_VIOL_SYSCLK; }
    if (f->pclk1_hz > CLK_PCLK1_MAX_HZ)   { mask |= CLK_VIOL_PCLK1; }
    if (f->pclk2_hz > CLK_PCLK2_MAX_HZ)   { mask |= CLK_VIOL_PCLK2; }
    if (f->pll_q_hz != CLK_USB_HZ)        { mask |= CLK_WARN_NOT_48M; }
    return mask;
}

int clk_flash_latency(uint32_t hclk_hz)
{
    if (hclk_hz > CLK_SYSCLK_MAX_HZ) {
        return -1;
    }
    if (hclk_hz == 0u) {
        return 0;
    }
    return (int)((hclk_hz - 1u) / 30000000u);   /* ceil(hclk / 30 MHz) - 1 */
}

/* Bus address ranges: APB1PERIPH_BASE, APB2PERIPH_BASE, AHB1PERIPH_BASE, AHB2PERIPH_BASE
 * and FMC_R_BASE / QSPI_R_BASE (AHB3) in stm32f446xx.h. */
static int on_apb1(uint32_t a) { return a >= 0x40000000u && a <= 0x4000FFFFu; }
static int on_apb2(uint32_t a) { return a >= 0x40010000u && a <= 0x4001FFFFu; }
static int on_ahb(uint32_t a)
{
    return (a >= 0x40020000u && a <= 0x4007FFFFu)      /* AHB1 */
        || (a >= 0x50000000u && a <= 0x5FFFFFFFu)      /* AHB2 */
        || (a >= 0xA0000000u && a <= 0xA0001FFFu);     /* AHB3 control registers */
}

uint32_t clk_bus_clock(const clk_freqs_t *f, uint32_t addr)
{
    if (f == NULL)     { return 0u; }
    if (on_apb1(addr)) { return f->pclk1_hz; }
    if (on_apb2(addr)) { return f->pclk2_hz; }
    if (on_ahb(addr))  { return f->hclk_hz; }
    return 0u;
}

uint32_t clk_timer_clock(const clk_freqs_t *f, uint32_t timer_base)
{
    if (f == NULL)           { return 0u; }
    if (on_apb1(timer_base)) { return f->tim_apb1_hz; }
    if (on_apb2(timer_base)) { return f->tim_apb2_hz; }
    return 0u;
}

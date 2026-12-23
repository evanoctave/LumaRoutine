/**
 * @file clocktree.h
 * @brief Lab 4.01, Part B - a host-side model of the STM32F446 clock tree.
 *
 * Given the raw values of three RCC registers (as you would read them in a debugger) and the
 * frequency of the board's HSE source, compute every clock the firmware depends on.
 *
 * This header is complete. Do not change it: the tests are written against it.
 * You implement the functions in clocktree.c.
 *
 * It is a MODEL: it does arithmetic on register values. It does not talk to a chip, and QEMU's
 * STM32F4 machines cannot help here because they do not model RCC at all.
 *
 * Field positions are those of third_party/cmsis/device-stm32f4/stm32f446xx.h
 * (RCC_PLLCFGR_*, RCC_CFGR_*, RCC_DCKCFGR_TIMPRE). Decode the fields yourself from that header
 * and from RM0390 "Reset and clock control (RCC)" - that is the exercise.
 */
#ifndef TB401_LAB_CLOCKTREE_H
#define TB401_LAB_CLOCKTREE_H

#include <stdint.h>

/** Internal high-speed RC oscillator frequency. */
#define CLK_HSI_HZ 16000000u

/* Operating limits of the STM32F446, as stated in RM0390 (RCC_PLLCFGR description) and
 * DS10693 (general operating conditions). Written from the author's knowledge of those
 * documents; look each one up yourself before you rely on it (lab.md, task B0). */
#define CLK_VCO_IN_MIN_HZ    1000000u   /**< PLL input after /PLLM                 */
#define CLK_VCO_IN_MAX_HZ    2000000u
#define CLK_VCO_OUT_MIN_HZ 100000000u   /**< VCO output (input x PLLN)             */
#define CLK_VCO_OUT_MAX_HZ 432000000u
#define CLK_SYSCLK_MAX_HZ  180000000u   /**< needs over-drive mode above 168 MHz   */
#define CLK_PCLK1_MAX_HZ    45000000u
#define CLK_PCLK2_MAX_HZ    90000000u
#define CLK_USB_HZ          48000000u   /**< what USB FS and SDIO need            */

/** The three registers the model reads. */
typedef struct {
    uint32_t pllcfgr;   /**< RCC->PLLCFGR */
    uint32_t cfgr;      /**< RCC->CFGR    */
    uint32_t dckcfgr;   /**< RCC->DCKCFGR (only the TIMPRE bit matters here) */
} clk_regs_t;

/** Every frequency in hertz. */
typedef struct {
    uint32_t pll_src_hz;    /**< HSI or HSE, whichever PLLSRC selects            */
    uint32_t vco_in_hz;     /**< pll_src / PLLM (integer division)               */
    uint32_t vco_out_hz;    /**< pll_src * PLLN / PLLM, computed without overflow
                                 and without losing precision to an early divide */
    uint32_t pll_p_hz;      /**< vco_out / PLLP - the "main PLL" output          */
    uint32_t pll_q_hz;      /**< vco_out / PLLQ - the 48 MHz domain              */
    uint32_t pll_r_hz;      /**< vco_out / PLLR                                  */
    uint32_t sysclk_hz;     /**< selected by CFGR.SWS (the STATUS field)         */
    uint32_t hclk_hz;       /**< sysclk / AHB prescaler (HPRE)                   */
    uint32_t pclk1_hz;      /**< hclk / APB1 prescaler (PPRE1)                   */
    uint32_t pclk2_hz;      /**< hclk / APB2 prescaler (PPRE2)                   */
    uint32_t tim_apb1_hz;   /**< kernel clock of the timers on APB1              */
    uint32_t tim_apb2_hz;   /**< kernel clock of the timers on APB2              */
} clk_freqs_t;

typedef enum {
    CLK_OK = 0,
    CLK_ERR_NULL,           /**< a pointer argument was NULL                               */
    CLK_ERR_NO_HSE,         /**< HSE is needed (as PLL source or as SYSCLK) but hse_hz == 0 */
    CLK_ERR_BAD_DIVIDER     /**< PLLM, PLLQ or PLLR field is 0: the division is undefined   */
} clk_status_t;

/** Bits of the mask returned by clk_check_limits(). */
#define CLK_VIOL_VCO_IN   (1u << 0)   /**< vco_in outside [CLK_VCO_IN_MIN_HZ, CLK_VCO_IN_MAX_HZ]     */
#define CLK_VIOL_VCO_OUT  (1u << 1)   /**< vco_out outside [CLK_VCO_OUT_MIN_HZ, CLK_VCO_OUT_MAX_HZ]  */
#define CLK_VIOL_SYSCLK   (1u << 2)   /**< sysclk above CLK_SYSCLK_MAX_HZ                            */
#define CLK_VIOL_PCLK1    (1u << 3)   /**< pclk1 above CLK_PCLK1_MAX_HZ                              */
#define CLK_VIOL_PCLK2    (1u << 4)   /**< pclk2 above CLK_PCLK2_MAX_HZ                              */
#define CLK_WARN_NOT_48M  (1u << 5)   /**< pll_q is not exactly CLK_USB_HZ (USB FS would not work)   */

/**
 * Decode the clock tree.
 *
 * @param regs    register values; must not be NULL
 * @param hse_hz  frequency of the HSE source on this board, 0 if there is none
 * @param out     receives every frequency; must not be NULL; left untouched on error
 * @return CLK_OK or the first error found, checked in the order of clk_status_t.
 */
clk_status_t clk_decode(const clk_regs_t *regs, uint32_t hse_hz, clk_freqs_t *out);

/** Return the OR of every CLK_VIOL_x / CLK_WARN_x that applies to @p f (0 if @p f is NULL). */
uint32_t clk_check_limits(const clk_freqs_t *f);

/**
 * Smallest number of flash wait states (FLASH_ACR.LATENCY) allowed for @p hclk_hz with
 * VDD between 2.7 V and 3.6 V: 0 up to 30 MHz inclusive, one more for each further 30 MHz.
 * @return 0..5, or -1 if hclk_hz is above CLK_SYSCLK_MAX_HZ.
 */
int clk_flash_latency(uint32_t hclk_hz);

/**
 * Frequency of the bus clock that reaches the peripheral at address @p addr: pclk1 for the
 * APB1 address range, pclk2 for APB2, hclk for AHB1/AHB2/AHB3, 0 for any other address or a
 * NULL @p f. Address ranges are the *PERIPH_BASE macros of stm32f446xx.h.
 */
uint32_t clk_bus_clock(const clk_freqs_t *f, uint32_t addr);

/**
 * Kernel clock of the timer whose registers start at @p timer_base: tim_apb1_hz if the
 * address is on APB1, tim_apb2_hz if on APB2, otherwise 0 (also for a NULL @p f).
 */
uint32_t clk_timer_clock(const clk_freqs_t *f, uint32_t timer_base);

#endif /* TB401_LAB_CLOCKTREE_H */

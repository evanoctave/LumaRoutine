/* Lab 4.01, Part B - acceptance tests for clocktree.c. Do not edit.
 *
 * Register values are written as raw hexadecimal on purpose: decoding them is the task.
 * Each test names the configuration in words so a failure tells you which rule you broke.
 */
#include "utest.h"
#include "clocktree.h"

#define MHZ(x) ((uint32_t)((x) * 1000000u))

/* RCC register values after reset (RM0390: RCC_PLLCFGR reset value 0x24003010, RCC_CFGR 0). */
static const clk_regs_t k_reset   = { 0x24003010u, 0x00000000u, 0x00000000u };
/* 8 MHz HSE -> PLL -> 180 MHz, AHB /1, APB1 /4, APB2 /2. */
static const clk_regs_t k_pll180  = { 0x28402D04u, 0x0000940Au, 0x00000000u };
/* 8 MHz HSE -> PLL -> 168 MHz with an exact 48 MHz on PLLQ. */
static const clk_regs_t k_pll168  = { 0x27405408u, 0x0000940Au, 0x00000000u };
/* 16 MHz HSI -> PLL -> 84 MHz, AHB /1, APB1 /2, APB2 /1. */
static const clk_regs_t k_hsi84   = { 0x27015410u, 0x0000100Au, 0x00000000u };

TEST(reset_configuration_runs_everything_from_hsi)
{
    clk_freqs_t f;
    ASSERT_EQ_INT(CLK_OK, clk_decode(&k_reset, 0u, &f));
    EXPECT_EQ_UINT(MHZ(16), f.sysclk_hz);
    EXPECT_EQ_UINT(MHZ(16), f.hclk_hz);
    EXPECT_EQ_UINT(MHZ(16), f.pclk1_hz);
    EXPECT_EQ_UINT(MHZ(16), f.pclk2_hz);
    EXPECT_EQ_UINT(MHZ(16), f.tim_apb1_hz);
    EXPECT_EQ_UINT(MHZ(16), f.tim_apb2_hz);
}

TEST(reset_pll_fields_are_decoded_even_though_the_pll_is_off)
{
    clk_freqs_t f;
    ASSERT_EQ_INT(CLK_OK, clk_decode(&k_reset, 0u, &f));
    EXPECT_EQ_UINT(MHZ(16),  f.pll_src_hz);
    EXPECT_EQ_UINT(MHZ(1),   f.vco_in_hz);
    EXPECT_EQ_UINT(MHZ(192), f.vco_out_hz);
    EXPECT_EQ_UINT(MHZ(96),  f.pll_p_hz);
    EXPECT_EQ_UINT(MHZ(48),  f.pll_q_hz);
    EXPECT_EQ_UINT(MHZ(96),  f.pll_r_hz);
    EXPECT_EQ_UINT(0u, clk_check_limits(&f));
}

TEST(pll_180_mhz_from_8_mhz_hse)
{
    clk_freqs_t f;
    ASSERT_EQ_INT(CLK_OK, clk_decode(&k_pll180, MHZ(8), &f));
    EXPECT_EQ_UINT(MHZ(8),   f.pll_src_hz);
    EXPECT_EQ_UINT(MHZ(2),   f.vco_in_hz);
    EXPECT_EQ_UINT(MHZ(360), f.vco_out_hz);
    EXPECT_EQ_UINT(MHZ(180), f.pll_p_hz);
    EXPECT_EQ_UINT(MHZ(45),  f.pll_q_hz);
    EXPECT_EQ_UINT(MHZ(180), f.sysclk_hz);
    EXPECT_EQ_UINT(MHZ(180), f.hclk_hz);
    EXPECT_EQ_UINT(MHZ(45),  f.pclk1_hz);
    EXPECT_EQ_UINT(MHZ(90),  f.pclk2_hz);
}

TEST(timers_on_a_divided_bus_run_at_twice_the_bus_clock)
{
    clk_freqs_t f;
    ASSERT_EQ_INT(CLK_OK, clk_decode(&k_pll180, MHZ(8), &f));
    EXPECT_EQ_UINT(MHZ(90),  f.tim_apb1_hz);
    EXPECT_EQ_UINT(MHZ(180), f.tim_apb2_hz);

    ASSERT_EQ_INT(CLK_OK, clk_decode(&k_hsi84, 0u, &f));
    EXPECT_EQ_UINT(MHZ(42), f.pclk1_hz);
    EXPECT_EQ_UINT(MHZ(84), f.tim_apb1_hz);      /* APB1 /2 -> x2 */
    EXPECT_EQ_UINT(MHZ(84), f.pclk2_hz);
    EXPECT_EQ_UINT(MHZ(84), f.tim_apb2_hz);      /* APB2 /1 -> x1 */
}

TEST(pll_180_cannot_also_make_48_mhz)
{
    clk_freqs_t f;
    ASSERT_EQ_INT(CLK_OK, clk_decode(&k_pll180, MHZ(8), &f));
    EXPECT_EQ_UINT(CLK_WARN_NOT_48M, clk_check_limits(&f));
}

TEST(pll_168_is_fully_legal_and_usb_capable)
{
    clk_freqs_t f;
    ASSERT_EQ_INT(CLK_OK, clk_decode(&k_pll168, MHZ(8), &f));
    EXPECT_EQ_UINT(MHZ(1),   f.vco_in_hz);
    EXPECT_EQ_UINT(MHZ(336), f.vco_out_hz);
    EXPECT_EQ_UINT(MHZ(168), f.sysclk_hz);
    EXPECT_EQ_UINT(MHZ(48),  f.pll_q_hz);
    EXPECT_EQ_UINT(MHZ(42),  f.pclk1_hz);
    EXPECT_EQ_UINT(MHZ(84),  f.pclk2_hz);
    EXPECT_EQ_UINT(0u, clk_check_limits(&f));
}

TEST(sysclk_follows_the_status_field_not_the_request_field)
{
    /* SW requests the PLL (0b10) but SWS still reports HSI (0b00): the switch has not
     * happened yet, so the system is still running at 16 MHz. */
    clk_regs_t r = k_pll180;
    r.cfgr = 0x00009402u;
    clk_freqs_t f;
    ASSERT_EQ_INT(CLK_OK, clk_decode(&r, MHZ(8), &f));
    EXPECT_EQ_UINT(MHZ(16), f.sysclk_hz);
    EXPECT_EQ_UINT(MHZ(4),  f.pclk1_hz);
}

TEST(hse_used_directly_as_sysclk)
{
    clk_regs_t r = k_reset;
    r.cfgr = 0x00000005u;
    clk_freqs_t f;
    ASSERT_EQ_INT(CLK_OK, clk_decode(&r, MHZ(8), &f));
    EXPECT_EQ_UINT(MHZ(8), f.sysclk_hz);
    EXPECT_EQ_UINT(MHZ(8), f.pclk1_hz);
    EXPECT_EQ_UINT(MHZ(16), f.pll_src_hz);       /* PLLSRC still selects HSI */
}

TEST(pllr_can_be_the_system_clock_on_this_device)
{
    /* HSE 8 MHz, PLLM 4, PLLN 180, PLLP 2, PLLQ 8, PLLR 3; SW = SWS = 0b11. */
    clk_regs_t r = { 0x38402D04u, 0x0000000Fu, 0u };
    clk_freqs_t f;
    ASSERT_EQ_INT(CLK_OK, clk_decode(&r, MHZ(8), &f));
    EXPECT_EQ_UINT(MHZ(120), f.pll_r_hz);
    EXPECT_EQ_UINT(MHZ(120), f.sysclk_hz);
}

TEST(ahb_prescaler_has_no_divide_by_32)
{
    clk_regs_t r = k_pll168;
    clk_freqs_t f;
    r.cfgr = 0x0000000Au | 0x00000070u;          /* HPRE = 0b0111 */
    ASSERT_EQ_INT(CLK_OK, clk_decode(&r, MHZ(8), &f));
    EXPECT_EQ_UINT(MHZ(168), f.hclk_hz);
    r.cfgr = 0x0000000Au | 0x000000B0u;          /* HPRE = 0b1011 */
    ASSERT_EQ_INT(CLK_OK, clk_decode(&r, MHZ(8), &f));
    EXPECT_EQ_UINT(10500000u, f.hclk_hz);
    r.cfgr = 0x0000000Au | 0x000000C0u;          /* HPRE = 0b1100 */
    ASSERT_EQ_INT(CLK_OK, clk_decode(&r, MHZ(8), &f));
    EXPECT_EQ_UINT(2625000u, f.hclk_hz);
    r.cfgr = 0x0000000Au | 0x000000F0u;          /* HPRE = 0b1111 */
    ASSERT_EQ_INT(CLK_OK, clk_decode(&r, MHZ(8), &f));
    EXPECT_EQ_UINT(328125u, f.hclk_hz);
}

TEST(timpre_changes_the_timer_multiplier)
{
    clk_regs_t r = k_pll180;
    clk_freqs_t f;
    r.dckcfgr = 0x01000000u;                     /* TIMPRE = 1, APB1 /4, APB2 /2 */
    ASSERT_EQ_INT(CLK_OK, clk_decode(&r, MHZ(8), &f));
    EXPECT_EQ_UINT(MHZ(180), f.tim_apb1_hz);
    EXPECT_EQ_UINT(MHZ(180), f.tim_apb2_hz);
    r.cfgr = 0x0000980Au;                        /* APB1 /8 */
    ASSERT_EQ_INT(CLK_OK, clk_decode(&r, MHZ(8), &f));
    EXPECT_EQ_UINT(22500000u, f.pclk1_hz);
    EXPECT_EQ_UINT(MHZ(90),   f.tim_apb1_hz);
    r.dckcfgr = 0u;                              /* TIMPRE = 0, APB1 /8 */
    ASSERT_EQ_INT(CLK_OK, clk_decode(&r, MHZ(8), &f));
    EXPECT_EQ_UINT(MHZ(45),   f.tim_apb1_hz);
}

TEST(vco_arithmetic_needs_64_bits)
{
    /* HSE 26 MHz, PLLM 26, PLLN 360, PLLP 2, PLLQ 8, PLLR 2: 26e6 x 360 overflows 32 bits. */
    clk_regs_t r = { 0x28405A1Au, 0x0000940Au, 0u };
    clk_freqs_t f;
    ASSERT_EQ_INT(CLK_OK, clk_decode(&r, MHZ(26), &f));
    EXPECT_EQ_UINT(MHZ(1),   f.vco_in_hz);
    EXPECT_EQ_UINT(MHZ(360), f.vco_out_hz);
    EXPECT_EQ_UINT(MHZ(180), f.sysclk_hz);
}

TEST(vco_arithmetic_multiplies_before_it_divides)
{
    /* HSE 12 MHz, PLLM 7, PLLN 105, PLLP 2, PLLQ 4, PLLR 2. 12e6/7 is not an integer. */
    clk_regs_t r = { 0x24401A47u, 0x0000940Au, 0u };
    clk_freqs_t f;
    ASSERT_EQ_INT(CLK_OK, clk_decode(&r, MHZ(12), &f));
    EXPECT_EQ_UINT(1714285u, f.vco_in_hz);
    EXPECT_EQ_UINT(MHZ(180), f.vco_out_hz);
    EXPECT_EQ_UINT(MHZ(90),  f.pll_p_hz);
}

TEST(errors_are_reported_in_order_and_leave_out_untouched)
{
    clk_freqs_t f;
    f.sysclk_hz = 12345u;
    EXPECT_EQ_INT(CLK_ERR_NULL, clk_decode(NULL, MHZ(8), &f));
    EXPECT_EQ_INT(CLK_ERR_NULL, clk_decode(&k_reset, MHZ(8), NULL));

    EXPECT_EQ_INT(CLK_ERR_NO_HSE, clk_decode(&k_pll180, 0u, &f));     /* PLL fed from HSE   */
    clk_regs_t r = k_reset;
    r.cfgr = 0x00000005u;
    EXPECT_EQ_INT(CLK_ERR_NO_HSE, clk_decode(&r, 0u, &f));            /* SYSCLK = HSE       */

    r = k_pll180;
    r.pllcfgr &= ~0x0000003Fu;                                        /* PLLM = 0           */
    EXPECT_EQ_INT(CLK_ERR_BAD_DIVIDER, clk_decode(&r, MHZ(8), &f));
    EXPECT_EQ_INT(CLK_ERR_NO_HSE, clk_decode(&r, 0u, &f));            /* earlier error wins */
    r = k_pll180;
    r.pllcfgr &= ~0x0F000000u;                                        /* PLLQ = 0           */
    EXPECT_EQ_INT(CLK_ERR_BAD_DIVIDER, clk_decode(&r, MHZ(8), &f));
    r = k_pll180;
    r.pllcfgr &= ~0x70000000u;                                        /* PLLR = 0           */
    EXPECT_EQ_INT(CLK_ERR_BAD_DIVIDER, clk_decode(&r, MHZ(8), &f));

    EXPECT_EQ_UINT(12345u, f.sysclk_hz);
}

TEST(limit_checker_flags_each_violation)
{
    clk_freqs_t f;
    /* HSE 8 MHz, PLLM 4, PLLN 216, PLLP 2, PLLQ 9: 216 MHz - overclocked on every bus. */
    clk_regs_t r = { 0x29403604u, 0x0000940Au, 0u };
    ASSERT_EQ_INT(CLK_OK, clk_decode(&r, MHZ(8), &f));
    EXPECT_EQ_UINT(MHZ(216), f.sysclk_hz);
    EXPECT_EQ_UINT(CLK_VIOL_SYSCLK | CLK_VIOL_PCLK1 | CLK_VIOL_PCLK2, clk_check_limits(&f));

    /* HSE 8 MHz, PLLM 2 -> 4 MHz into the VCO; PLLN 50 -> 200 MHz; PLLP 2; PLLQ 4. */
    clk_regs_t r2 = { 0x24400C82u, 0x0000940Au, 0u };
    ASSERT_EQ_INT(CLK_OK, clk_decode(&r2, MHZ(8), &f));
    EXPECT_EQ_UINT(MHZ(4), f.vco_in_hz);
    EXPECT_EQ_UINT(CLK_VIOL_VCO_IN | CLK_WARN_NOT_48M, clk_check_limits(&f));

    /* HSI, PLLM 16, PLLN 64 -> VCO 64 MHz (too low); PLLP 2; PLLQ 2. */
    clk_regs_t r3 = { 0x22001010u, 0x00000000u, 0u };
    ASSERT_EQ_INT(CLK_OK, clk_decode(&r3, 0u, &f));
    EXPECT_EQ_UINT(MHZ(64), f.vco_out_hz);
    EXPECT_EQ_UINT(CLK_VIOL_VCO_OUT | CLK_WARN_NOT_48M, clk_check_limits(&f));

    EXPECT_EQ_UINT(0u, clk_check_limits(NULL));
}

TEST(limits_are_inclusive)
{
    clk_freqs_t f;
    ASSERT_EQ_INT(CLK_OK, clk_decode(&k_pll180, MHZ(8), &f));   /* exactly 2 / 180 / 45 / 90 MHz */
    EXPECT_EQ_UINT(0u, clk_check_limits(&f) & ~CLK_WARN_NOT_48M);
    f.pclk1_hz += 1u;
    EXPECT_EQ_UINT(CLK_VIOL_PCLK1, clk_check_limits(&f) & ~CLK_WARN_NOT_48M);
}

TEST(flash_wait_states)
{
    EXPECT_EQ_INT(0, clk_flash_latency(0u));
    EXPECT_EQ_INT(0, clk_flash_latency(MHZ(16)));
    EXPECT_EQ_INT(0, clk_flash_latency(MHZ(30)));
    EXPECT_EQ_INT(1, clk_flash_latency(MHZ(30) + 1u));
    EXPECT_EQ_INT(2, clk_flash_latency(MHZ(84)));
    EXPECT_EQ_INT(4, clk_flash_latency(MHZ(150)));
    EXPECT_EQ_INT(5, clk_flash_latency(MHZ(168)));
    EXPECT_EQ_INT(5, clk_flash_latency(MHZ(180)));
    EXPECT_EQ_INT(-1, clk_flash_latency(MHZ(180) + 1u));
}

TEST(the_bus_decides_the_clock)
{
    clk_freqs_t f;
    ASSERT_EQ_INT(CLK_OK, clk_decode(&k_pll180, MHZ(8), &f));
    EXPECT_EQ_UINT(MHZ(45),  clk_bus_clock(&f, 0x40004400u));   /* USART2          */
    EXPECT_EQ_UINT(MHZ(90),  clk_bus_clock(&f, 0x40011000u));   /* USART1          */
    EXPECT_EQ_UINT(MHZ(90),  clk_bus_clock(&f, 0x40013000u));   /* SPI1            */
    EXPECT_EQ_UINT(MHZ(45),  clk_bus_clock(&f, 0x40003800u));   /* SPI2            */
    EXPECT_EQ_UINT(MHZ(180), clk_bus_clock(&f, 0x40020000u));   /* GPIOA           */
    EXPECT_EQ_UINT(MHZ(180), clk_bus_clock(&f, 0x40026400u));   /* DMA2            */
    EXPECT_EQ_UINT(MHZ(180), clk_bus_clock(&f, 0x50000000u));   /* USB OTG FS      */
    EXPECT_EQ_UINT(0u,       clk_bus_clock(&f, 0x20000000u));   /* SRAM: no bus clock gate */
    EXPECT_EQ_UINT(0u,       clk_bus_clock(&f, 0xE000ED00u));   /* core peripheral */
    EXPECT_EQ_UINT(0u,       clk_bus_clock(NULL, 0x40004400u));

    EXPECT_EQ_UINT(MHZ(90),  clk_timer_clock(&f, 0x40000000u));  /* TIM2 on APB1    */
    EXPECT_EQ_UINT(MHZ(180), clk_timer_clock(&f, 0x40010000u));  /* TIM1 on APB2    */
    EXPECT_EQ_UINT(MHZ(180), clk_timer_clock(&f, 0x40014000u));  /* TIM9 on APB2    */
    EXPECT_EQ_UINT(0u,       clk_timer_clock(&f, 0x40020000u));  /* not a timer bus */
    EXPECT_EQ_UINT(0u,       clk_timer_clock(NULL, 0x40000000u));
}

int main(void)
{
    RUN_TEST(reset_configuration_runs_everything_from_hsi);
    RUN_TEST(reset_pll_fields_are_decoded_even_though_the_pll_is_off);
    RUN_TEST(pll_180_mhz_from_8_mhz_hse);
    RUN_TEST(timers_on_a_divided_bus_run_at_twice_the_bus_clock);
    RUN_TEST(pll_180_cannot_also_make_48_mhz);
    RUN_TEST(pll_168_is_fully_legal_and_usb_capable);
    RUN_TEST(sysclk_follows_the_status_field_not_the_request_field);
    RUN_TEST(hse_used_directly_as_sysclk);
    RUN_TEST(pllr_can_be_the_system_clock_on_this_device);
    RUN_TEST(ahb_prescaler_has_no_divide_by_32);
    RUN_TEST(timpre_changes_the_timer_multiplier);
    RUN_TEST(vco_arithmetic_needs_64_bits);
    RUN_TEST(vco_arithmetic_multiplies_before_it_divides);
    RUN_TEST(errors_are_reported_in_order_and_leave_out_untouched);
    RUN_TEST(limit_checker_flags_each_violation);
    RUN_TEST(limits_are_inclusive);
    RUN_TEST(flash_wait_states);
    RUN_TEST(the_bus_decides_the_clock);
    return UTEST_REPORT();
}

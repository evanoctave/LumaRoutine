/* Tests for the exercise solutions of chapter 4.01. Host only. */
#include "utest.h"
#include "ex_solutions.h"

TEST(reset_cause_power_on_value)
{
    /* RM0390 gives 0x0E000000 as the RCC_CSR value after a power-on reset:
     * PORRSTF, PINRSTF and BORRSTF together. */
    EXPECT_EQ_STR("power-on", reset_cause(0x0E000000u));
}

TEST(reset_cause_priority)
{
    EXPECT_EQ_STR("pin",                  reset_cause(0x04000000u));
    EXPECT_EQ_STR("brown-out",            reset_cause(0x06000000u));
    EXPECT_EQ_STR("software",             reset_cause(0x14000000u));
    EXPECT_EQ_STR("independent-watchdog", reset_cause(0x24000000u));
    EXPECT_EQ_STR("window-watchdog",      reset_cause(0x44000000u));
    EXPECT_EQ_STR("low-power",            reset_cause(0x84000000u));
    EXPECT_EQ_STR("unknown",              reset_cause(0x00000000u));
    EXPECT_EQ_STR("unknown",              reset_cause(0x01000003u));   /* RMVF, LSIRDY, LSION only */
    /* Flags accumulate until RMVF is written: a watchdog reset after a power-up that never
     * cleared the flags still reports the watchdog. */
    EXPECT_EQ_STR("independent-watchdog", reset_cause(0x2E000000u));
}

TEST(bitband_matches_the_cmsis_constants)
{
    EXPECT_EQ_UINT(0x22000000u, bitband_alias(0x20000000u, 0u));   /* SRAM1_BB_BASE   */
    EXPECT_EQ_UINT(0x22380000u, bitband_alias(0x2001C000u, 0u));   /* SRAM2_BB_BASE   */
    EXPECT_EQ_UINT(0x42000000u, bitband_alias(0x40000000u, 0u));   /* PERIPH_BB_BASE  */
    EXPECT_EQ_UINT(0x42480000u, bitband_alias(0x40024000u, 0u));   /* BKPSRAM_BB_BASE */
}

TEST(bitband_bits)
{
    EXPECT_EQ_UINT(0x42400294u, bitband_alias(0x40020014u, 5u));   /* GPIOA->ODR bit 5 */
    EXPECT_EQ_UINT(0x2200001Cu, bitband_alias(0x20000000u, 7u));
    EXPECT_EQ_UINT(0x22000020u, bitband_alias(0x20000001u, 0u));
    EXPECT_EQ_UINT(bitband_alias(0x20000001u, 0u), bitband_alias(0x20000000u, 8u));
    EXPECT_EQ_UINT(0x23FFFFFCu, bitband_alias(0x200FFFFFu, 7u));   /* last alias word  */
}

TEST(bitband_rejects_what_is_not_bit_bandable)
{
    EXPECT_EQ_UINT(0u, bitband_alias(0x08000000u, 0u));    /* flash                     */
    EXPECT_EQ_UINT(0u, bitband_alias(0x20100000u, 0u));    /* past the first MiB        */
    EXPECT_EQ_UINT(0u, bitband_alias(0x50000000u, 0u));    /* AHB2: outside the region  */
    EXPECT_EQ_UINT(0u, bitband_alias(0xE000ED00u, 0u));    /* core peripherals          */
    EXPECT_EQ_UINT(0u, bitband_alias(0x20000000u, 32u));
    EXPECT_EQ_UINT(0u, bitband_alias(0x200FFFFFu, 8u));    /* would leave the region    */
}

TEST(pll_180_from_8_mhz)
{
    pll_cfg_t c;
    ASSERT_TRUE(pll_solve(8000000u, 180000000u, false, &c));
    EXPECT_EQ_UINT(4u, c.pllm);
    EXPECT_EQ_UINT(180u, c.plln);
    EXPECT_EQ_UINT(2u, c.pllp);
    EXPECT_EQ_UINT(8u, c.pllq);
    EXPECT_EQ_UINT(360000000u, c.vco_hz);
}

TEST(pll_180_with_usb_is_impossible)
{
    pll_cfg_t c = { 1u, 1u, 1u, 1u, 1u };
    EXPECT_FALSE(pll_solve(8000000u, 180000000u, true, &c));
    EXPECT_EQ_UINT(1u, c.pllm);                            /* untouched on failure */
}

TEST(pll_168_with_usb)
{
    pll_cfg_t c;
    ASSERT_TRUE(pll_solve(8000000u, 168000000u, true, &c));
    EXPECT_EQ_UINT(4u, c.pllm);
    EXPECT_EQ_UINT(168u, c.plln);
    EXPECT_EQ_UINT(2u, c.pllp);
    EXPECT_EQ_UINT(7u, c.pllq);
}

TEST(pll_84_from_hsi_with_usb_needs_p4)
{
    pll_cfg_t c;
    ASSERT_TRUE(pll_solve(16000000u, 84000000u, true, &c));
    EXPECT_EQ_UINT(8u, c.pllm);
    EXPECT_EQ_UINT(168u, c.plln);
    EXPECT_EQ_UINT(4u, c.pllp);
    EXPECT_EQ_UINT(7u, c.pllq);
}

TEST(pll_from_25_mhz_uses_a_non_integer_vco_input)
{
    pll_cfg_t c;
    ASSERT_TRUE(pll_solve(25000000u, 100000000u, false, &c));
    EXPECT_EQ_UINT(13u, c.pllm);                           /* 1.923 MHz into the VCO */
    EXPECT_EQ_UINT(104u, c.plln);
    EXPECT_EQ_UINT(2u, c.pllp);
    EXPECT_EQ_UINT(200000000u, c.vco_hz);
    EXPECT_EQ_UINT(5u, c.pllq);                            /* 40 MHz: the nearest not above 48 */
}

TEST(pll_rejects_the_unreachable)
{
    pll_cfg_t c;
    EXPECT_FALSE(pll_solve(8000000u, 300000000u, false, &c));   /* VCO would need 600 MHz    */
    EXPECT_FALSE(pll_solve(8000000u, 1000000u, false, &c));     /* below VCO_min / 8         */
    EXPECT_FALSE(pll_solve(500000u, 100000000u, false, &c));    /* input too slow for PLLM>=2 */
    EXPECT_FALSE(pll_solve(0u, 100000000u, false, &c));
    EXPECT_FALSE(pll_solve(8000000u, 100000000u, false, NULL));
}

int main(void)
{
    RUN_TEST(reset_cause_power_on_value);
    RUN_TEST(reset_cause_priority);
    RUN_TEST(bitband_matches_the_cmsis_constants);
    RUN_TEST(bitband_bits);
    RUN_TEST(bitband_rejects_what_is_not_bit_bandable);
    RUN_TEST(pll_180_from_8_mhz);
    RUN_TEST(pll_180_with_usb_is_impossible);
    RUN_TEST(pll_168_with_usb);
    RUN_TEST(pll_84_from_hsi_with_usb_needs_p4);
    RUN_TEST(pll_from_25_mhz_uses_a_non_integer_vco_input);
    RUN_TEST(pll_rejects_the_unreachable);
    return UTEST_REPORT();
}

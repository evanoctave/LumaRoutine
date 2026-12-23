/* host/test_usart_min.c -- host tests for usart_min.c and reg_io.h against fake register
 * blocks. The "registers" are ordinary structs in RAM; fake_bus.c gives them access-type
 * behaviour and records the bus traffic. Nothing here touches hardware. */
#include <stddef.h>
#include <string.h>

#include "stm32f446xx.h"

#include "../bitband.h"
#include "../reg_io.h"
#include "../usart_min.h"
#include "fake_bus.h"
#include "utest.h"

/* The compiler cross-checks the manual against the header: these are the offsets printed in
 * RM0390 (USART register map, RCC register map). A typo in either place stops the build. */
_Static_assert(offsetof(USART_TypeDef, SR) == 0x00u, "USART_SR offset");
_Static_assert(offsetof(USART_TypeDef, CR1) == 0x0Cu, "USART_CR1 offset");
_Static_assert(offsetof(USART_TypeDef, GTPR) == 0x18u, "USART_GTPR offset");
_Static_assert(offsetof(RCC_TypeDef, APB1ENR) == 0x40u, "RCC_APB1ENR offset");
_Static_assert(offsetof(EXTI_TypeDef, PR) == 0x14u, "EXTI_PR offset");
_Static_assert(USART_CR2_STOP_Msk == 0x3000u && USART_CR2_STOP_Pos == 12u, "CR2.STOP field");

#define USART_SR_RESET_VALUE 0x000000C0u /* TXE | TC, RM0390 USART status register */

static USART_TypeDef usart;
static RCC_TypeDef rcc;
static EXTI_TypeDef exti;

static void setup(void)
{
    memset(&usart, 0, sizeof usart);
    memset(&rcc, 0, sizeof rcc);
    memset(&exti, 0, sizeof exti);
    usart.SR = USART_SR_RESET_VALUE;
    fb_reset();
}

/* SR as the reference manual describes it: TC, RXNE, LBD and CTS are rc_w0, every other
 * flag is read-only (owned by hardware), the remaining bits are reserved. */
static void describe_usart_sr(void)
{
    struct fb_access sr = { .rc_w0 = USART_SR_TC | USART_SR_RXNE | USART_SR_LBD | USART_SR_CTS };
    fb_describe(&usart.SR, sr);
}

/* ---- state-based tests: look at the registers afterwards -------------------------------- */

TEST(start_sets_ue_and_te_and_keeps_the_rest_of_cr1)
{
    setup();
    usart.CR1 = USART_CR1_M | USART_CR1_PCE; /* configuration somebody else made */

    usart_min_start(&usart, 0x8Bu);

    EXPECT_EQ_UINT(0x8Bu, usart.BRR);
    EXPECT_EQ_UINT(USART_CR1_M | USART_CR1_PCE | USART_CR1_UE | USART_CR1_TE, usart.CR1);
}

TEST(set_stop_bits_replaces_the_whole_field_and_nothing_else)
{
    setup();
    usart.CR2 = REG_FIELD_CONST(USART_CR2_STOP, USART_MIN_STOP_1_5) | USART_CR2_LINEN;

    usart_min_set_stop_bits(&usart, USART_MIN_STOP_2);

    EXPECT_EQ_UINT(0x2000u | USART_CR2_LINEN, usart.CR2);
    EXPECT_EQ_UINT(USART_MIN_STOP_2, usart_min_get_stop_bits(&usart));
}

TEST(field_macros_shift_mask_and_extract)
{
    EXPECT_EQ_UINT(0x2000u, REG_FIELD_CONST(USART_CR2_STOP, 2));
    EXPECT_EQ_UINT(0x3000u, REG_FIELD_PREP(USART_CR2_STOP, 7u)); /* 7 does not fit: masked */
    EXPECT_EQ_UINT(3u, REG_FIELD_GET(USART_CR2_STOP, 0xFFFFFFFFu));
    EXPECT_EQ_UINT(0x0123u, REG_FIELD_GET(USART_BRR_DIV_Mantissa, 0x1234u));
}

/* ---- interaction-based tests: look at the bus traffic ----------------------------------- */

TEST(start_is_one_write_of_brr_then_a_read_modify_write_of_cr1)
{
    setup();

    usart_min_start(&usart, 0x8Bu);

    ASSERT_EQ_UINT(3u, fb_count());
    EXPECT_TRUE(fb_at(0)->kind == FB_WRITE && fb_at(0)->reg == &usart.BRR);
    EXPECT_TRUE(fb_at(1)->kind == FB_READ && fb_at(1)->reg == &usart.CR1);
    EXPECT_TRUE(fb_at(2)->kind == FB_WRITE && fb_at(2)->reg == &usart.CR1);
    EXPECT_EQ_UINT(USART_CR1_UE | USART_CR1_TE, fb_at(2)->value);
}

TEST(clear_tc_is_a_single_write_that_leaves_rxne_alone)
{
    setup();
    describe_usart_sr();
    usart.SR = USART_SR_TXE | USART_SR_TC | USART_SR_RXNE; /* a byte arrived as well */

    usart_min_clear_tc(&usart);

    EXPECT_EQ_UINT(USART_SR_TXE | USART_SR_RXNE, usart.SR);
    EXPECT_EQ_UINT(0u, fb_reads_of(&usart.SR)); /* no read: not a read-modify-write */
    ASSERT_EQ_UINT(1u, fb_writes_of(&usart.SR));
    EXPECT_EQ_UINT(0xFFFFFFBFu, fb_at(0)->value);
}

TEST(putc_reads_sr_once_then_writes_dr_when_txe_is_set)
{
    setup();
    describe_usart_sr();

    EXPECT_TRUE(usart_min_putc(&usart, 'A', 5u));

    EXPECT_EQ_UINT(1u, fb_reads_of(&usart.SR));
    EXPECT_EQ_UINT(1u, fb_writes_of(&usart.DR));
    EXPECT_EQ_UINT('A', usart.DR);
}

TEST(putc_gives_up_without_writing_dr_when_txe_never_comes)
{
    setup();
    describe_usart_sr();
    usart.SR = 0u; /* transmitter busy forever */

    EXPECT_FALSE(usart_min_putc(&usart, 'A', 5u));

    EXPECT_EQ_UINT(5u, fb_reads_of(&usart.SR));
    EXPECT_EQ_UINT(0u, fb_writes_of(&usart.DR));
}

/* ---- the model demonstrating hazards the chapter describes ------------------------------ */

TEST(model_rmw_on_an_rc_w1_register_clears_every_pending_flag)
{
    struct fb_access pr = { .rc_w1 = 0x007FFFFFu }; /* EXTI_PR: lines 0..22, all rc_w1 */
    setup();
    fb_describe(&exti.PR, pr);

    exti.PR = EXTI_PR_PR0 | EXTI_PR_PR13;      /* two events pending */
    reg_set_bits(&exti.PR, EXTI_PR_PR13);      /* the classic bug: EXTI->PR |= EXTI_PR_PR13 */
    EXPECT_EQ_UINT(0u, exti.PR);               /* line 0's event was destroyed too */

    exti.PR = EXTI_PR_PR0 | EXTI_PR_PR13;
    reg_clear_flags_w1(&exti.PR, EXTI_PR_PR13); /* correct: EXTI->PR = EXTI_PR_PR13 */
    EXPECT_EQ_UINT(EXTI_PR_PR0, exti.PR);
}

TEST(model_read_to_clear_bit_is_consumed_by_the_first_read)
{
    static volatile uint32_t ctrl;                 /* stands for SysTick CTRL */
    struct fb_access a = { .rw = 0x7u, .rc_r = 1u << 16 }; /* COUNTFLAG is bit 16 */
    setup();
    fb_describe(&ctrl, a);
    ctrl = (1u << 16) | 0x5u;

    EXPECT_EQ_UINT(0x00010005u, reg_read(&ctrl));
    EXPECT_EQ_UINT(0x00000005u, reg_read(&ctrl));
}

TEST(model_unclocked_peripheral_ignores_writes_until_the_enable_bit_is_set)
{
    setup();
    fb_clock_gate(&usart, sizeof usart, &rcc.APB1ENR, RCC_APB1ENR_USART2EN);
    usart.SR = 0u; /* the gate hides the real contents anyway */

    usart_min_start(&usart, 0x8Bu); /* forgot the clock */
    EXPECT_EQ_UINT(0u, usart.BRR);
    EXPECT_EQ_UINT(0u, usart.CR1);

    fb_clear_log();
    usart_min_clock_on(&rcc);
    ASSERT_EQ_UINT(3u, fb_count()); /* read, write (the |=), then the dummy read */
    EXPECT_TRUE(fb_at(2)->kind == FB_READ && fb_at(2)->reg == &rcc.APB1ENR);
    EXPECT_EQ_UINT(RCC_APB1ENR_USART2EN, fb_at(2)->value);

    usart_min_start(&usart, 0x8Bu);
    EXPECT_EQ_UINT(0x8Bu, usart.BRR);
    EXPECT_EQ_UINT(USART_CR1_UE | USART_CR1_TE, usart.CR1);
}

TEST(bitband_alias_addresses_match_the_hand_calculation)
{
    uint32_t gpioa_odr = (uint32_t)GPIOA_BASE + (uint32_t)offsetof(GPIO_TypeDef, ODR);

    EXPECT_EQ_UINT(0x40020014u, gpioa_odr);
    EXPECT_EQ_UINT(0x42400294u, bitband_alias_addr(gpioa_odr, 5u));
    EXPECT_EQ_UINT((uint32_t)SRAM_BB_BASE, bitband_alias_addr((uint32_t)SRAM1_BASE, 0u));
    EXPECT_EQ_UINT((uint32_t)PERIPH_BB_BASE, bitband_alias_addr((uint32_t)PERIPH_BASE, 0u));
    EXPECT_EQ_UINT(0u, bitband_alias_addr(0x40100000u, 0u)); /* past the 1 MiB region */
    EXPECT_EQ_UINT(0u, bitband_alias_addr(0xE000E010u, 0u)); /* SysTick: not bit-banded */
}

int main(void)
{
    RUN_TEST(start_sets_ue_and_te_and_keeps_the_rest_of_cr1);
    RUN_TEST(set_stop_bits_replaces_the_whole_field_and_nothing_else);
    RUN_TEST(field_macros_shift_mask_and_extract);
    RUN_TEST(start_is_one_write_of_brr_then_a_read_modify_write_of_cr1);
    RUN_TEST(clear_tc_is_a_single_write_that_leaves_rxne_alone);
    RUN_TEST(putc_reads_sr_once_then_writes_dr_when_txe_is_set);
    RUN_TEST(putc_gives_up_without_writing_dr_when_txe_never_comes);
    RUN_TEST(model_rmw_on_an_rc_w1_register_clears_every_pending_flag);
    RUN_TEST(model_read_to_clear_bit_is_consumed_by_the_first_read);
    RUN_TEST(model_unclocked_peripheral_ignores_writes_until_the_enable_bit_is_set);
    RUN_TEST(bitband_alias_addresses_match_the_hand_calculation);
    return UTEST_REPORT();
}

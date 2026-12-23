/* ex05_reg_slots.c -- solution to exercise 5: registers that are arrays of equal-width
 * fields ("slots"), such as GPIOx_MODER (sixteen 2-bit slots) or GPIOx_AFRL (eight 4-bit
 * slots). Host program with its own tests; the registers are plain variables.
 */
#include <stdbool.h>
#include <stdint.h>

#include "utest.h"

/** Mask of `width` low bits without ever shifting by 32. width must be 1..32. */
static uint32_t low_mask(unsigned width)
{
    return (width >= 32u) ? 0xFFFFFFFFu : ((1u << width) - 1u);
}

/** A slot is valid when the width divides the register and the slot index is in range. */
static bool slot_valid(unsigned slot, unsigned width)
{
    return width >= 1u && width <= 32u && (32u % width) == 0u && slot < (32u / width);
}

/**
 * Write `value` into slot `slot` of `*reg`; all other slots keep their value.
 * Invalid slot/width or a value that does not fit: return false and do not touch *reg.
 * Otherwise one read and one write.
 */
static bool reg_slot_write(volatile uint32_t *reg, unsigned slot, unsigned width, uint32_t value)
{
    uint32_t mask, shift, regval;

    if (!slot_valid(slot, width) || value > low_mask(width)) {
        return false;
    }
    shift = slot * width;            /* <= 31 because slot < 32 / width */
    mask = low_mask(width) << shift;
    regval = *reg;                   /* read   */
    regval = (regval & ~mask) | (value << shift);
    *reg = regval;                   /* write  */
    return true;
}

/** Read slot `slot`; returns 0 for an invalid slot/width. One read. */
static uint32_t reg_slot_read(const volatile uint32_t *reg, unsigned slot, unsigned width)
{
    if (!slot_valid(slot, width)) {
        return 0u;
    }
    return (*reg >> (slot * width)) & low_mask(width);
}

TEST(moder_style_two_bit_slots)
{
    volatile uint32_t moder = 0xA8000000u; /* GPIOA_MODER reset value in RM0390 */

    EXPECT_TRUE(reg_slot_write(&moder, 5u, 2u, 1u)); /* PA5 -> output */
    EXPECT_EQ_UINT(0xA8000400u, moder);
    EXPECT_EQ_UINT(1u, reg_slot_read(&moder, 5u, 2u));
    EXPECT_EQ_UINT(2u, reg_slot_read(&moder, 15u, 2u));
    EXPECT_TRUE(reg_slot_write(&moder, 15u, 2u, 0u)); /* the top slot, writing zeros */
    EXPECT_EQ_UINT(0x28000400u, moder);
}

TEST(afr_style_four_bit_slots)
{
    volatile uint32_t afrl = 0xFFFFFFFFu;

    EXPECT_TRUE(reg_slot_write(&afrl, 2u, 4u, 7u)); /* PA2 -> AF7 */
    EXPECT_EQ_UINT(0xFFFFF7FFu, afrl);
    EXPECT_EQ_UINT(7u, reg_slot_read(&afrl, 2u, 4u));
}

TEST(whole_register_is_one_32_bit_slot)
{
    volatile uint32_t reg = 0u;

    EXPECT_TRUE(reg_slot_write(&reg, 0u, 32u, 0xDEADBEEFu));
    EXPECT_EQ_UINT(0xDEADBEEFu, reg_slot_read(&reg, 0u, 32u));
}

TEST(invalid_requests_leave_the_register_alone)
{
    volatile uint32_t reg = 0x12345678u;

    EXPECT_FALSE(reg_slot_write(&reg, 16u, 2u, 1u)); /* slot out of range */
    EXPECT_FALSE(reg_slot_write(&reg, 0u, 2u, 4u));  /* value too wide    */
    EXPECT_FALSE(reg_slot_write(&reg, 0u, 3u, 1u));  /* 3 does not divide 32 */
    EXPECT_FALSE(reg_slot_write(&reg, 0u, 0u, 0u));
    EXPECT_FALSE(reg_slot_write(&reg, 0u, 33u, 0u));
    EXPECT_EQ_UINT(0x12345678u, reg);
    EXPECT_EQ_UINT(0u, reg_slot_read(&reg, 8u, 4u));
}

int main(void)
{
    RUN_TEST(moder_style_two_bit_slots);
    RUN_TEST(afr_style_four_bit_slots);
    RUN_TEST(whole_register_is_one_32_bit_slot);
    RUN_TEST(invalid_requests_leave_the_register_alone);
    return UTEST_REPORT();
}

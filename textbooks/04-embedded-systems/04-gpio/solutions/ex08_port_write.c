/* Solution to exercise 8: change several pins of one port in the same clock cycle, with one
 * register write, without disturbing the other pins and without a read-modify-write. */
#include "gpio_fake.h"
#include "utest.h"

/**
 * Make the output latches of the pins selected by `mask` equal to the corresponding bits of
 * `value`; all other latches keep their state.
 *
 * One store to BSRR: bits to raise go in the set half, bits to lower in the reset half. A pin
 * outside `mask` gets a 0 in both halves, which BSRR defines as "no action". No pin appears in
 * both halves, so the set-over-reset priority never comes into play.
 */
static void gpio_port_write_masked(gpio_regs_t *port, uint16_t mask, uint16_t value)
{
    const uint32_t set = (uint32_t)(mask & value);
    const uint32_t reset = (uint32_t)(mask & (uint16_t)~value);
    port->BSRR = (reset << 16) | set;
}

static fake_gpio_t f;

TEST(writes_a_nibble_without_touching_neighbours)
{
    fake_gpio_reset(&f, 'B');
    f.regs.ODR = 0xA5A5u;
    gpio_port_write_masked(&f.regs, 0x00F0u, 0x0030u);     /* PB7..PB4 <- 0b0011 */
    EXPECT_EQ_UINT(0x00C00030u, f.regs.BSRR);              /* reset 7,6; set 5,4: one write */
    fake_gpio_settle(&f);
    EXPECT_EQ_UINT(0xA535u, f.regs.ODR);
}

TEST(value_bits_outside_the_mask_are_ignored)
{
    fake_gpio_reset(&f, 'B');
    f.regs.ODR = 0x0000u;
    gpio_port_write_masked(&f.regs, 0x000Fu, 0xFFFFu);
    fake_gpio_settle(&f);
    EXPECT_EQ_UINT(0x000Fu, f.regs.ODR);
}

TEST(empty_mask_changes_nothing)
{
    fake_gpio_reset(&f, 'B');
    f.regs.ODR = 0x1234u;
    gpio_port_write_masked(&f.regs, 0x0000u, 0xFFFFu);
    EXPECT_EQ_UINT(0u, f.regs.BSRR);
    fake_gpio_settle(&f);
    EXPECT_EQ_UINT(0x1234u, f.regs.ODR);
}

TEST(full_mask_is_a_plain_port_write)
{
    fake_gpio_reset(&f, 'B');
    f.regs.ODR = 0xFFFFu;
    gpio_port_write_masked(&f.regs, 0xFFFFu, 0x8001u);
    fake_gpio_settle(&f);
    EXPECT_EQ_UINT(0x8001u, f.regs.ODR);
}

int main(void)
{
    RUN_TEST(writes_a_nibble_without_touching_neighbours);
    RUN_TEST(value_bits_outside_the_mask_are_ignored);
    RUN_TEST(empty_mask_changes_nothing);
    RUN_TEST(full_mask_is_a_plain_port_write);
    return UTEST_REPORT();
}

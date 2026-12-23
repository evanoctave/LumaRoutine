/* Unit tests for gpio_drv.c against the RAM register model in gpio_fake.c (host only). */
#include "gpio_drv.h"
#include "gpio_fake.h"
#include "utest.h"

static fake_gpio_t g_a;      /* stands in for GPIOA */
static fake_gpio_t g_b;      /* stands in for GPIOB */

static const gpio_config_t k_led_cfg = {
    .mode = GPIO_MODE_OUTPUT, .otype = GPIO_OTYPE_PUSH_PULL, .speed = GPIO_SPEED_LOW,
    .pull = GPIO_PULL_NONE, .alternate = 0u
};

static gpio_pin_t pa(unsigned n) { return (gpio_pin_t){ &g_a.regs, (uint8_t)n }; }
static gpio_pin_t pb(unsigned n) { return (gpio_pin_t){ &g_b.regs, (uint8_t)n }; }

static void setup(void)
{
    fake_gpio_reset(&g_a, 'A');
    fake_gpio_reset(&g_b, 'B');
}

TEST(clock_enable_sets_one_bit_and_keeps_the_rest)
{
    volatile uint32_t ahb1enr = 0x00100000u;             /* some other AHB1 peripheral already on */
    EXPECT_EQ_INT(GPIO_OK, gpio_clock_enable(&ahb1enr, 2u));      /* GPIOC */
    EXPECT_EQ_UINT(0x00100004u, ahb1enr);
    EXPECT_EQ_INT(GPIO_ERR_ARG, gpio_clock_enable(&ahb1enr, 8u)); /* F446 has ports A..H only */
    EXPECT_EQ_INT(GPIO_ERR_ARG, gpio_clock_enable(NULL, 0u));
    EXPECT_EQ_UINT(0x00100004u, ahb1enr);
}

TEST(init_output_changes_only_its_own_fields)
{
    setup();
    EXPECT_EQ_INT(GPIO_OK, gpio_init(pa(5), &k_led_cfg));
    /* reset value 0xA8000000 (SWD pins in alternate mode) must survive; PA5 field = 01 */
    EXPECT_EQ_UINT(0xA8000400u, g_a.regs.MODER);
    EXPECT_EQ_UINT(0x00000000u, g_a.regs.OTYPER);
    EXPECT_EQ_UINT(0x0C000000u, g_a.regs.OSPEEDR);
    EXPECT_EQ_UINT(0x64000000u, g_a.regs.PUPDR);
    EXPECT_EQ_UINT(0u, g_a.regs.AFR[0]);
    EXPECT_EQ_UINT(0u, g_a.regs.AFR[1]);
}

TEST(init_clears_the_old_field_before_setting_the_new_one)
{
    setup();
    g_a.regs.MODER |= 0x3u << 10;                        /* PA5 was analog (11) */
    g_a.regs.PUPDR |= 0x2u << 10;                        /* ... with a pull-down */
    EXPECT_EQ_INT(GPIO_OK, gpio_init(pa(5), &k_led_cfg));
    EXPECT_EQ_UINT(0x1u, (g_a.regs.MODER >> 10) & 0x3u); /* 01, not 11: a bare |= would fail here */
    EXPECT_EQ_UINT(0x0u, (g_a.regs.PUPDR >> 10) & 0x3u);
}

TEST(init_alternate_on_a_low_pin_uses_afrl)
{
    setup();
    const gpio_config_t usart_tx = { .mode = GPIO_MODE_ALTERNATE, .otype = GPIO_OTYPE_PUSH_PULL,
                                     .speed = GPIO_SPEED_MEDIUM, .pull = GPIO_PULL_NONE, .alternate = 7u };
    EXPECT_EQ_INT(GPIO_OK, gpio_init(pa(2), &usart_tx));
    EXPECT_EQ_UINT(0x00000700u, g_a.regs.AFR[0]);        /* 4 bits per pin: pin 2 -> bits 11:8 */
    EXPECT_EQ_UINT(0u, g_a.regs.AFR[1]);
    EXPECT_EQ_UINT(0xA8000020u, g_a.regs.MODER);         /* pin 2 -> bits 5:4 = 10 */
    EXPECT_EQ_UINT(0x0C000010u, g_a.regs.OSPEEDR);
}

TEST(init_alternate_on_a_high_pin_uses_afrh)
{
    setup();
    const gpio_config_t i2c_sda = { .mode = GPIO_MODE_ALTERNATE, .otype = GPIO_OTYPE_OPEN_DRAIN,
                                    .speed = GPIO_SPEED_LOW, .pull = GPIO_PULL_UP, .alternate = 4u };
    EXPECT_EQ_INT(GPIO_OK, gpio_init(pb(9), &i2c_sda));
    EXPECT_EQ_UINT(0u, g_b.regs.AFR[0]);
    EXPECT_EQ_UINT(0x00000040u, g_b.regs.AFR[1]);        /* pin 9 -> AFRH bits 7:4 */
    EXPECT_EQ_UINT(0x00000200u, g_b.regs.OTYPER);
    EXPECT_EQ_UINT(0x00040100u, g_b.regs.PUPDR);         /* reset 0x100 (PB4) | 01 << 18 */
    EXPECT_EQ_UINT(0x00080280u, g_b.regs.MODER);         /* reset 0x280 | 10 << 18 */
}

TEST(init_rejects_bad_arguments_without_writing)
{
    setup();
    gpio_config_t bad = k_led_cfg;
    bad.alternate = 16u;
    EXPECT_EQ_INT(GPIO_ERR_ARG, gpio_init(pa(5), &bad));
    EXPECT_EQ_INT(GPIO_ERR_ARG, gpio_init(pa(16), &k_led_cfg));
    EXPECT_EQ_INT(GPIO_ERR_ARG, gpio_init(pa(5), NULL));
    EXPECT_EQ_INT(GPIO_ERR_ARG, gpio_init((gpio_pin_t){ NULL, 5u }, &k_led_cfg));
    EXPECT_EQ_UINT(0xA8000000u, g_a.regs.MODER);
}

TEST(write_is_a_single_store_to_bsrr)
{
    setup();
    (void)gpio_init(pa(5), &k_led_cfg);
    gpio_write(pa(5), true);
    EXPECT_EQ_UINT(0x00000020u, g_a.regs.BSRR);          /* set half, bit 5 */
    EXPECT_EQ_UINT(0u, g_a.regs.ODR);                    /* the driver itself never wrote ODR */
    fake_gpio_settle(&g_a);
    EXPECT_EQ_UINT(0x0020u, g_a.regs.ODR);               /* the hardware did */
    gpio_write(pa(5), false);
    EXPECT_EQ_UINT(0x00200000u, g_a.regs.BSRR);          /* reset half, bit 5 + 16 */
    fake_gpio_settle(&g_a);
    EXPECT_EQ_UINT(0u, g_a.regs.ODR);
}

TEST(bsrr_set_wins_over_reset_in_the_model)
{
    setup();
    g_a.regs.BSRR = GPIO_BSRR_SET(5) | GPIO_BSRR_RESET(5) | GPIO_BSRR_RESET(6);
    g_a.regs.ODR = 0x0040u;
    fake_gpio_settle(&g_a);
    EXPECT_EQ_UINT(0x0020u, g_a.regs.ODR);               /* pin 5 set, pin 6 reset */
}

TEST(output_level_can_be_latched_before_the_pin_becomes_an_output)
{
    setup();
    g_a.float_level = 0x0000u;
    gpio_write(pa(5), true);                             /* PA5 is still an input here */
    fake_gpio_settle(&g_a);
    EXPECT_EQ_UINT(0u, fake_gpio_pad_levels(&g_a) & 0x20u);  /* pad not driven yet */
    (void)gpio_init(pa(5), &k_led_cfg);
    fake_gpio_settle(&g_a);
    EXPECT_EQ_UINT(0x20u, fake_gpio_pad_levels(&g_a) & 0x20u); /* high from the first instant */
}

TEST(toggle_inverts_only_its_pin)
{
    setup();
    (void)gpio_init(pa(5), &k_led_cfg);
    g_a.regs.ODR = 0x0080u;                              /* PA7 latch already high */
    gpio_toggle(pa(5));
    EXPECT_EQ_UINT(0x00000020u, g_a.regs.BSRR);          /* no bit of pin 7 in the write */
    fake_gpio_settle(&g_a);
    EXPECT_EQ_UINT(0x00A0u, g_a.regs.ODR);
    gpio_toggle(pa(5));
    EXPECT_EQ_UINT(0x00200000u, g_a.regs.BSRR);
    fake_gpio_settle(&g_a);
    EXPECT_EQ_UINT(0x0080u, g_a.regs.ODR);
}

TEST(read_returns_the_pad_not_the_latch)
{
    setup();
    const gpio_config_t od = { .mode = GPIO_MODE_OUTPUT, .otype = GPIO_OTYPE_OPEN_DRAIN,
                               .speed = GPIO_SPEED_LOW, .pull = GPIO_PULL_UP, .alternate = 0u };
    (void)gpio_init(pb(7), &od);
    gpio_write(pb(7), true);                             /* release the line */
    fake_gpio_settle(&g_b);
    EXPECT_TRUE(gpio_read(pb(7)));                       /* pulled up */
    fake_gpio_drive(&g_b, 7u, 0);                        /* another open-drain device pulls it low */
    fake_gpio_settle(&g_b);
    EXPECT_FALSE(gpio_read(pb(7)));                      /* latch says 1, wire says 0 */
    EXPECT_EQ_UINT(0x0080u, g_b.regs.ODR);
    EXPECT_EQ_UINT(0u, fake_gpio_contention(&g_b));      /* nobody is fighting: that is the point */
}

TEST(floating_input_reads_noise_until_a_pull_is_enabled)
{
    setup();
    const unsigned pin = 0u;
    g_a.float_level = 0x0001u;
    fake_gpio_settle(&g_a);
    const bool first = gpio_read(pa(pin));
    g_a.float_level = 0x0000u;                           /* a hand moves near the wire */
    fake_gpio_settle(&g_a);
    EXPECT_TRUE(first != gpio_read(pa(pin)));            /* same circuit, different answer */

    const gpio_config_t in_pu = { .mode = GPIO_MODE_INPUT, .otype = GPIO_OTYPE_PUSH_PULL,
                                  .speed = GPIO_SPEED_LOW, .pull = GPIO_PULL_UP, .alternate = 0u };
    (void)gpio_init(pa(pin), &in_pu);
    fake_gpio_settle(&g_a);
    EXPECT_TRUE(gpio_read(pa(pin)));                     /* defined: high */
    g_a.float_level = 0x0001u;
    fake_gpio_settle(&g_a);
    EXPECT_TRUE(gpio_read(pa(pin)));                     /* noise no longer matters */
    fake_gpio_drive(&g_a, pin, 0);                       /* button to ground pressed */
    fake_gpio_settle(&g_a);
    EXPECT_FALSE(gpio_read(pa(pin)));
}

TEST(analog_mode_reads_zero)
{
    setup();
    const gpio_config_t an = { .mode = GPIO_MODE_ANALOG, .otype = GPIO_OTYPE_PUSH_PULL,
                               .speed = GPIO_SPEED_LOW, .pull = GPIO_PULL_NONE, .alternate = 0u };
    (void)gpio_init(pa(1), &an);
    fake_gpio_drive(&g_a, 1u, 1);
    fake_gpio_settle(&g_a);
    EXPECT_FALSE(gpio_read(pa(1)));
}

TEST(push_pull_against_an_external_driver_is_flagged_as_a_short)
{
    setup();
    (void)gpio_init(pa(5), &k_led_cfg);
    gpio_write(pa(5), true);
    fake_gpio_drive(&g_a, 5u, 0);                        /* someone else drives the same net low */
    fake_gpio_settle(&g_a);
    EXPECT_EQ_UINT(0x0020u, fake_gpio_contention(&g_a));
}

int main(void)
{
    RUN_TEST(clock_enable_sets_one_bit_and_keeps_the_rest);
    RUN_TEST(init_output_changes_only_its_own_fields);
    RUN_TEST(init_clears_the_old_field_before_setting_the_new_one);
    RUN_TEST(init_alternate_on_a_low_pin_uses_afrl);
    RUN_TEST(init_alternate_on_a_high_pin_uses_afrh);
    RUN_TEST(init_rejects_bad_arguments_without_writing);
    RUN_TEST(write_is_a_single_store_to_bsrr);
    RUN_TEST(bsrr_set_wins_over_reset_in_the_model);
    RUN_TEST(output_level_can_be_latched_before_the_pin_becomes_an_output);
    RUN_TEST(toggle_inverts_only_its_pin);
    RUN_TEST(read_returns_the_pad_not_the_latch);
    RUN_TEST(floating_input_reads_noise_until_a_pull_is_enabled);
    RUN_TEST(analog_mode_reads_zero);
    RUN_TEST(push_pull_against_an_external_driver_is_flagged_as_a_short);
    return UTEST_REPORT();
}

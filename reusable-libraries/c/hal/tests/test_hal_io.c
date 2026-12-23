/* GPIO, ADC, PWM and clock: interface wrappers and mocks. */
#include "eos/hal/mock/adc.h"
#include "eos/hal/mock/clock.h"
#include "eos/hal/mock/gpio.h"
#include "eos/hal/mock/pwm.h"
#include "utest.h"

static uint32_t rng_state = 0x1234ABCDu;
static uint32_t rnd(uint32_t n) /* xorshift32, fixed seed */
{
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    return rng_state % n;
}

static const eos_hal_gpio_config_t OUT = {
    EOS_HAL_GPIO_OUTPUT, EOS_HAL_GPIO_PULL_NONE, EOS_HAL_GPIO_PUSH_PULL };
static const eos_hal_gpio_config_t IN_UP = {
    EOS_HAL_GPIO_INPUT, EOS_HAL_GPIO_PULL_UP, EOS_HAL_GPIO_PUSH_PULL };

TEST(wrappers_reject_null_handles_and_missing_ops)
{
    static const eos_hal_gpio_ops_t no_gpio;
    static const eos_hal_adc_ops_t no_adc;
    static const eos_hal_pwm_ops_t no_pwm;
    static const eos_hal_clock_ops_t no_clock;
    const eos_hal_gpio_t g = { &no_gpio, NULL }, g0 = eos_hal_mock_gpio_iface(NULL);
    const eos_hal_adc_t a = { &no_adc, NULL }, a0 = eos_hal_mock_adc_iface(NULL);
    const eos_hal_pwm_t p = { &no_pwm, NULL }, p0 = eos_hal_mock_pwm_iface(NULL);
    const eos_hal_clock_t c = { &no_clock, NULL }, c0 = eos_hal_mock_clock_iface(NULL);
    bool b;
    uint8_t u8;
    uint16_t u16;
    uint32_t u32;

    EXPECT_EQ_INT(EOS_ERR_UNSUPPORTED, eos_hal_gpio_configure(&g, 0u, &OUT));
    EXPECT_EQ_INT(EOS_ERR_UNSUPPORTED, eos_hal_gpio_write(&g, 0u, true));
    EXPECT_EQ_INT(EOS_ERR_UNSUPPORTED, eos_hal_gpio_read(&g, 0u, &b));
    EXPECT_EQ_INT(EOS_ERR_UNSUPPORTED, eos_hal_gpio_toggle(&g, 0u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_gpio_configure(&g0, 0u, &OUT));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_gpio_configure(&g, 0u, NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_gpio_write(NULL, 0u, true));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_gpio_read(&g0, 0u, &b));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_gpio_read(&g, 0u, NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_gpio_toggle(&g0, 0u));

    EXPECT_EQ_INT(EOS_ERR_UNSUPPORTED, eos_hal_adc_read_raw(&a, 0u, &u16));
    EXPECT_EQ_INT(EOS_ERR_UNSUPPORTED, eos_hal_adc_resolution_bits(&a, &u8));
    EXPECT_EQ_INT(EOS_ERR_UNSUPPORTED, eos_hal_adc_reference_mv(&a, &u32));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_adc_read_raw(&a0, 0u, &u16));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_adc_read_raw(&a, 0u, NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_adc_resolution_bits(&a0, &u8));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_adc_reference_mv(&a, NULL));

    EXPECT_EQ_INT(EOS_ERR_UNSUPPORTED, eos_hal_pwm_set_frequency(&p, 0u, 1u));
    EXPECT_EQ_INT(EOS_ERR_UNSUPPORTED, eos_hal_pwm_set_duty(&p, 0u, 0u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_pwm_set_frequency(&p0, 0u, 1u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_pwm_set_duty(&p0, 0u, 0u));

    EXPECT_EQ_INT(EOS_ERR_UNSUPPORTED, eos_hal_clock_millis(&c, &u32));
    EXPECT_EQ_INT(EOS_ERR_UNSUPPORTED, eos_hal_clock_micros(&c, &u32));
    EXPECT_EQ_INT(EOS_ERR_UNSUPPORTED, eos_hal_clock_delay_ms(&c, 1u));
    EXPECT_EQ_INT(EOS_ERR_UNSUPPORTED, eos_hal_clock_delay_us(&c, 1u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_clock_millis(&c0, &u32));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_clock_micros(&c, NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_clock_delay_ms(&c0, 1u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_clock_delay_us(NULL, 1u));
}

TEST(gpio_contract_errors)
{
    static eos_hal_mock_gpio_t m;
    ASSERT_EQ_INT(EOS_OK, eos_hal_mock_gpio_init(&m));
    const eos_hal_gpio_t g = eos_hal_mock_gpio_iface(&m);
    const uint32_t past = EOS_HAL_MOCK_GPIO_PINS;
    eos_hal_gpio_config_t bad = OUT;
    bool b;
    bad.dir = (eos_hal_gpio_dir_t)2;
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_gpio_configure(&g, 0u, &bad));
    bad = OUT;
    bad.pull = (eos_hal_gpio_pull_t)3;
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_gpio_configure(&g, 0u, &bad));
    bad = OUT;
    bad.drive = (eos_hal_gpio_drive_t)2;
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_gpio_configure(&g, 0u, &bad));

    EXPECT_EQ_INT(EOS_ERR_STATE, eos_hal_gpio_write(&g, 0u, true));
    EXPECT_EQ_INT(EOS_ERR_STATE, eos_hal_gpio_read(&g, 0u, &b));
    EXPECT_EQ_INT(EOS_ERR_STATE, eos_hal_gpio_toggle(&g, 0u));
    EXPECT_EQ_INT(EOS_ERR_STATE, eos_hal_mock_gpio_level(&m, 0u, &b));
    ASSERT_EQ_INT(EOS_OK, eos_hal_gpio_configure(&g, 31u, &IN_UP)); /* last pin */
    EXPECT_EQ_INT(EOS_ERR_STATE, eos_hal_gpio_write(&g, 31u, true));
    EXPECT_EQ_INT(EOS_ERR_STATE, eos_hal_gpio_toggle(&g, 31u));

    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_hal_gpio_configure(&g, past, &OUT));
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_hal_gpio_write(&g, past, true));
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_hal_gpio_read(&g, past, &b));
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_hal_gpio_toggle(&g, past));
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_hal_mock_gpio_drive(&m, past, true));
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_hal_mock_gpio_release(&m, past));
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_hal_mock_gpio_script(&m, past, &b, 1u));
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_hal_mock_gpio_level(&m, past, &b));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_mock_gpio_init(NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_mock_gpio_drive(NULL, 0u, true));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_mock_gpio_release(NULL, 0u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_mock_gpio_script(&m, 0u, NULL, 1u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_mock_gpio_script(&m, 0u, &b, 0u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_mock_gpio_level(&m, 0u, NULL));
}

TEST(gpio_open_drain_script_and_log)
{
    static eos_hal_mock_gpio_t m;
    static const bool button[] = { true, false, false };
    (void)eos_hal_mock_gpio_init(&m);
    const eos_hal_gpio_t g = eos_hal_mock_gpio_iface(&m);
    const eos_hal_gpio_config_t od = {
        EOS_HAL_GPIO_OUTPUT, EOS_HAL_GPIO_PULL_UP, EOS_HAL_GPIO_OPEN_DRAIN };
    bool b = false;

    ASSERT_EQ_INT(EOS_OK, eos_hal_gpio_configure(&g, 1u, &od));
    (void)eos_hal_gpio_write(&g, 1u, true); /* released: the pull-up wins */
    (void)eos_hal_gpio_read(&g, 1u, &b);
    EXPECT_TRUE(b);
    (void)eos_hal_mock_gpio_drive(&m, 1u, false); /* another device pulls low */
    (void)eos_hal_gpio_read(&g, 1u, &b);
    EXPECT_FALSE(b);
    (void)eos_hal_mock_gpio_release(&m, 1u);
    EXPECT_EQ_UINT(3, m.log_count); /* up, down, up */
    EXPECT_TRUE(m.log[0].level);
    EXPECT_FALSE(m.log[1].level);

    ASSERT_EQ_INT(EOS_OK, eos_hal_gpio_configure(&g, 2u, &IN_UP));
    ASSERT_EQ_INT(EOS_OK, eos_hal_mock_gpio_script(&m, 2u, button, 3u));
    static const bool expect[] = { true, false, false, false };
    for (size_t i = 0u; i < 4u; i++) {
        (void)eos_hal_gpio_read(&g, 2u, &b);
        EXPECT_EQ_INT(expect[i], b);
    }

    for (size_t i = 0u; i < EOS_HAL_MOCK_GPIO_LOG + 5u; i++) {
        (void)eos_hal_mock_gpio_drive(&m, 2u, i % 2u == 0u);
    }
    EXPECT_EQ_UINT(EOS_HAL_MOCK_GPIO_LOG, m.log_count);
    EXPECT_TRUE(m.log_dropped > 0u);
}

TEST(gpio_random_against_model)
{
    static eos_hal_mock_gpio_t m;
    (void)eos_hal_mock_gpio_init(&m);
    const eos_hal_gpio_t g = eos_hal_mock_gpio_iface(&m);
    bool latch = false, driven = false, ext = false;
    eos_hal_gpio_config_t cfg = OUT;
    (void)eos_hal_gpio_configure(&g, 4u, &cfg);
    for (int step = 0; step < 4000; step++) {
        bool is_out = cfg.dir == EOS_HAL_GPIO_OUTPUT;
        bool v = rnd(2u) != 0u;
        switch (rnd(5u)) {
        case 0:
            cfg.dir = (eos_hal_gpio_dir_t)rnd(2u);
            cfg.pull = (eos_hal_gpio_pull_t)rnd(3u);
            cfg.drive = (eos_hal_gpio_drive_t)rnd(2u);
            EXPECT_EQ_INT(EOS_OK, eos_hal_gpio_configure(&g, 4u, &cfg));
            break;
        case 1:
            EXPECT_EQ_INT(is_out ? EOS_OK : EOS_ERR_STATE, eos_hal_gpio_write(&g, 4u, v));
            latch = is_out ? v : latch;
            break;
        case 2:
            EXPECT_EQ_INT(is_out ? EOS_OK : EOS_ERR_STATE, eos_hal_gpio_toggle(&g, 4u));
            latch = is_out ? !latch : latch;
            break;
        case 3:
            (void)eos_hal_mock_gpio_drive(&m, 4u, v);
            driven = true;
            ext = v;
            break;
        default:
            (void)eos_hal_mock_gpio_release(&m, 4u);
            driven = false;
            break;
        }
        bool pulled = driven ? ext : cfg.pull == EOS_HAL_GPIO_PULL_UP;
        bool want = pulled;
        if (cfg.dir == EOS_HAL_GPIO_OUTPUT) {
            want = cfg.drive == EOS_HAL_GPIO_PUSH_PULL ? latch : (latch && pulled);
        }
        bool got = false;
        ASSERT_EQ_INT(EOS_OK, eos_hal_gpio_read(&g, 4u, &got));
        ASSERT_EQ_INT(want, got);
    }
}

TEST(adc_sequences_and_errors)
{
    static eos_hal_mock_adc_t m;
    static const uint16_t seq[] = { 0u, 100u, 4095u };
    static const uint16_t too_big[] = { 4096u };
    uint16_t raw = 0u;
    uint8_t bits = 0u;
    uint32_t mv = 0u;
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_mock_adc_init(NULL, 12u, 3300u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_mock_adc_init(&m, 0u, 3300u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_mock_adc_init(&m, 17u, 3300u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_mock_adc_init(&m, 12u, 0u));
    ASSERT_EQ_INT(EOS_OK, eos_hal_mock_adc_init(&m, 12u, 3300u));
    const eos_hal_adc_t a = eos_hal_mock_adc_iface(&m);
    EXPECT_EQ_INT(EOS_OK, eos_hal_adc_resolution_bits(&a, &bits));
    EXPECT_EQ_INT(12, bits);
    EXPECT_EQ_INT(EOS_OK, eos_hal_adc_reference_mv(&a, &mv));
    EXPECT_EQ_UINT(3300, mv);

    EXPECT_EQ_INT(EOS_ERR_STATE, eos_hal_adc_read_raw(&a, 0u, &raw));
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_hal_adc_read_raw(&a, 16u, &raw));
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_hal_mock_adc_program(&m, 16u, seq, 3u, false));
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_hal_mock_adc_program(&m, 0u, too_big, 1u, false));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_mock_adc_program(&m, 0u, NULL, 1u, false));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_mock_adc_program(&m, 0u, seq, 0u, false));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_mock_adc_fail_next(&m, EOS_OK));

    ASSERT_EQ_INT(EOS_OK, eos_hal_mock_adc_program(&m, 0u, seq, 3u, false));
    ASSERT_EQ_INT(EOS_OK, eos_hal_mock_adc_program(&m, 15u, seq, 3u, true));
    static const uint16_t held[] = { 0u, 100u, 4095u, 4095u };
    static const uint16_t looped[] = { 0u, 100u, 4095u, 0u };
    for (size_t i = 0u; i < 4u; i++) {
        (void)eos_hal_adc_read_raw(&a, 0u, &raw);
        EXPECT_EQ_UINT(held[i], raw);
        (void)eos_hal_adc_read_raw(&a, 15u, &raw);
        EXPECT_EQ_UINT(looped[i], raw);
    }
    (void)eos_hal_mock_adc_fail_next(&m, EOS_ERR_TIMEOUT);
    EXPECT_EQ_INT(EOS_ERR_TIMEOUT, eos_hal_adc_read_raw(&a, 15u, &raw));
    EXPECT_EQ_INT(EOS_OK, eos_hal_adc_read_raw(&a, 15u, &raw));
    EXPECT_EQ_UINT(100, raw); /* the failed conversion consumed nothing */
}

TEST(adc_millivolt_conversion_boundaries)
{
    uint32_t mv = 1u, prev = 0u;
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_adc_to_mv(0u, 12u, 3300u, NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_adc_to_mv(0u, 0u, 3300u, &mv));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_adc_to_mv(0u, 17u, 3300u, &mv));
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_hal_adc_to_mv(2u, 1u, 3300u, &mv));
    EXPECT_EQ_INT(EOS_OK, eos_hal_adc_to_mv(65535u, 16u, UINT32_MAX, &mv));
    EXPECT_EQ_UINT(UINT32_MAX, mv);
    for (uint32_t raw = 0u; raw <= 4095u; raw++) {
        ASSERT_EQ_INT(EOS_OK, eos_hal_adc_to_mv((uint16_t)raw, 12u, 3300u, &mv));
        ASSERT_TRUE(mv >= prev);
        double exact = (double)raw * 3300.0 / 4095.0;
        EXPECT_NEAR(exact, mv, 0.5001);
        prev = mv;
    }
    EXPECT_EQ_UINT(3300, prev);
}

TEST(pwm_records_and_validates)
{
    static eos_hal_mock_pwm_t m;
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_mock_pwm_init(NULL, 1000u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_mock_pwm_init(&m, 0u));
    ASSERT_EQ_INT(EOS_OK, eos_hal_mock_pwm_init(&m, 1000u));
    const eos_hal_pwm_t p = eos_hal_mock_pwm_iface(&m);
    EXPECT_EQ_INT(EOS_ERR_STATE, eos_hal_pwm_set_duty(&p, 0u, 1u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_pwm_set_frequency(&p, 0u, 0u));
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_hal_pwm_set_frequency(&p, 0u, 1001u));
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_hal_pwm_set_frequency(&p, 8u, 1u));
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_hal_pwm_set_duty(&p, 8u, 1u));
    EXPECT_EQ_INT(EOS_OK, eos_hal_pwm_set_frequency(&p, 7u, 1000u));
    EXPECT_EQ_INT(EOS_OK, eos_hal_pwm_set_duty(&p, 7u, 0u));
    EXPECT_EQ_INT(EOS_OK, eos_hal_pwm_set_duty(&p, 7u, EOS_HAL_PWM_DUTY_MAX));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_pwm_set_duty(&p, 7u, EOS_HAL_PWM_DUTY_MAX + 1u));
    EXPECT_EQ_INT(EOS_OK, eos_hal_pwm_set_frequency(&p, 7u, 50u));
    EXPECT_EQ_UINT(EOS_HAL_PWM_DUTY_MAX, m.duty[7]); /* ratio kept */
    EXPECT_EQ_UINT(4, m.log_count);
    EXPECT_TRUE(m.log[1].is_duty);
    for (size_t i = 0u; i < EOS_HAL_MOCK_PWM_LOG; i++) {
        EXPECT_EQ_INT(EOS_OK, eos_hal_pwm_set_duty(&p, 7u, 1u));
    }
    EXPECT_EQ_UINT(4, m.log_dropped);
}

TEST(clock_wraps_and_delays)
{
    static eos_hal_mock_clock_t m;
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_mock_clock_init(NULL, 0u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_mock_clock_advance(NULL, 1u));
    /* 5 ms before the millisecond counter wraps. */
    ASSERT_EQ_INT(EOS_OK, eos_hal_mock_clock_init(&m, ((UINT64_C(1) << 32) - 5u) * 1000u));
    const eos_hal_clock_t c = eos_hal_mock_clock_iface(&m);
    uint32_t start = 0u, now = 0u;
    (void)eos_hal_clock_millis(&c, &start);
    EXPECT_EQ_UINT(UINT32_MAX - 4u, start);
    (void)eos_hal_clock_delay_ms(&c, 9u);
    (void)eos_hal_clock_millis(&c, &now);
    EXPECT_EQ_UINT(4, now);
    EXPECT_FALSE(eos_hal_clock_elapsed(now, start, 10u));
    (void)eos_hal_clock_delay_us(&c, 1000u);
    (void)eos_hal_clock_millis(&c, &now);
    EXPECT_TRUE(eos_hal_clock_elapsed(now, start, 10u));
    EXPECT_TRUE(eos_hal_clock_elapsed(start, start, 0u));

    (void)eos_hal_mock_clock_init(&m, UINT32_MAX);
    m.auto_advance_us = 3u;
    (void)eos_hal_clock_micros(&c, &start);
    (void)eos_hal_clock_micros(&c, &now);
    EXPECT_EQ_UINT(UINT32_MAX, start);
    EXPECT_EQ_UINT(2, now);
    (void)eos_hal_mock_clock_advance(&m, 10u);
    (void)eos_hal_clock_micros(&c, &now);
    EXPECT_EQ_UINT(15, now);
}

int main(void)
{
    RUN_TEST(wrappers_reject_null_handles_and_missing_ops);
    RUN_TEST(gpio_contract_errors);
    RUN_TEST(gpio_open_drain_script_and_log);
    RUN_TEST(gpio_random_against_model);
    RUN_TEST(adc_sequences_and_errors);
    RUN_TEST(adc_millivolt_conversion_boundaries);
    RUN_TEST(pwm_records_and_validates);
    RUN_TEST(clock_wraps_and_delays);
    return UTEST_REPORT();
}

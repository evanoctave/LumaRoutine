/**
 * @file test_timing_host.c
 * @brief Tests for the host clock port. Real time is involved, so the checks are limited to
 *        properties that hold on any machine however slow or loaded: the clock does not go
 *        backwards, and it advances far enough for a timeout to expire. Nothing asserts an
 *        upper bound on how long something takes.
 */
#include <stdint.h>

#include "eos/timing_host.h"
#include "utest.h"

TEST(host_clock_init_errors)
{
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_host_clock_ms(NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_host_clock_us(NULL));
}

TEST(host_clocks_do_not_go_backwards)
{
    eos_timing_clock_t ms;
    eos_timing_clock_t us;
    ASSERT_EQ_INT(EOS_OK, eos_timing_host_clock_ms(&ms));
    ASSERT_EQ_INT(EOS_OK, eos_timing_host_clock_us(&us));

    eos_timing_tick_t prev_ms = eos_timing_now(&ms);
    eos_timing_tick_t prev_us = eos_timing_now(&us);
    for (int i = 0; i < 10000; i++) {
        const eos_timing_tick_t now_ms = eos_timing_now(&ms);
        const eos_timing_tick_t now_us = eos_timing_now(&us);
        /* Wraparound-safe "not before": works even if the 32-bit value wraps during the loop. */
        ASSERT_TRUE(eos_timing_compare(now_ms, prev_ms) >= 0);
        ASSERT_TRUE(eos_timing_compare(now_us, prev_us) >= 0);
        prev_ms = now_ms;
        prev_us = now_us;
    }
}

TEST(host_clock_advances_and_drives_a_timeout)
{
    eos_timing_clock_t us;
    eos_timing_timeout_t timeout;
    ASSERT_EQ_INT(EOS_OK, eos_timing_host_clock_us(&us));

    const eos_timing_tick_t before = eos_timing_now(&us);
    ASSERT_EQ_INT(EOS_OK, eos_timing_timeout_start(&timeout, &us, 3000u)); /* 3 ms */

    /* Poll like a main loop would. The loop ends only if the clock really advances; the poll
     * limit turns a stuck clock into a test failure instead of a hang. No upper bound on the
     * elapsed time is asserted: a loaded machine may take arbitrarily long. */
    unsigned polls = 0u;
    while (!eos_timing_timeout_expired(&timeout)) {
        eos_timing_host_sleep_ms(1u);
        polls++;
        ASSERT_TRUE(polls < 100000u);
    }
    EXPECT_TRUE(eos_timing_elapsed(eos_timing_now(&us), before) >= 3000u);

    eos_timing_host_sleep_ms(0u); /* returns at once; must not hang or crash */
}

int main(void)
{
    RUN_TEST(host_clock_init_errors);
    RUN_TEST(host_clocks_do_not_go_backwards);
    RUN_TEST(host_clock_advances_and_drives_a_timeout);
    return UTEST_REPORT();
}

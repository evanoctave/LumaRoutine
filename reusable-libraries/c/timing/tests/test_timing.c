/**
 * @file test_timing.c
 * @brief Unit tests for eos_timing. Every test drives the fake clock; nothing here depends on
 *        real time. Tests whose name ends in `_across_wrap` start a few ticks before UINT32_MAX
 *        and move the clock through 0.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "eos/compiler.h"
#include "eos/timing.h"
#include "utest.h"

/* ---- shared fixtures ----------------------------------------------------------------------- */

static eos_timing_fake_t g_fake;
static eos_timing_clock_t g_clk;

static void clock_at(eos_timing_tick_t start)
{
    (void)eos_timing_fake_init(&g_fake, &g_clk, start);
}

/* xorshift32: a tiny deterministic generator, so a failing randomized test fails the same way
 * on every machine and every run. */
static uint32_t g_rng;

static void rng_seed(uint32_t seed)
{
    g_rng = seed;
}

static uint32_t rng_next(void)
{
    g_rng ^= g_rng << 13;
    g_rng ^= g_rng >> 17;
    g_rng ^= g_rng << 5;
    return g_rng;
}

/* Uniform enough for tests: a value in [0, bound). */
static uint32_t rng_below(uint32_t bound)
{
    return rng_next() % bound;
}

/* ============================================================================================
 * Tick arithmetic
 * ========================================================================================== */

TEST(elapsed_without_and_across_wrap)
{
    EXPECT_EQ_UINT(0u, eos_timing_elapsed(5u, 5u));
    EXPECT_EQ_UINT(95u, eos_timing_elapsed(100u, 5u));
    /* 0x10 ticks before the wrap to 0x10 ticks after it: 0x20 ticks really passed. */
    EXPECT_EQ_UINT(0x20u, eos_timing_elapsed(0x00000010u, 0xFFFFFFF0u));
    EXPECT_EQ_UINT(1u, eos_timing_elapsed(0u, UINT32_MAX));
    /* The longest measurable interval: 2^32 - 1 ticks. */
    EXPECT_EQ_UINT(UINT32_MAX, eos_timing_elapsed(4u, 5u));
}

TEST(deadline_passed_boundaries)
{
    EXPECT_TRUE(eos_timing_deadline_passed(100u, 100u)); /* reached exactly */
    EXPECT_TRUE(eos_timing_deadline_passed(101u, 100u));
    EXPECT_FALSE(eos_timing_deadline_passed(99u, 100u));

    /* Deadline just after the wrap, checked from just before and just after. */
    EXPECT_FALSE(eos_timing_deadline_passed(0xFFFFFFFEu, 3u));
    EXPECT_FALSE(eos_timing_deadline_passed(2u, 3u));
    EXPECT_TRUE(eos_timing_deadline_passed(3u, 3u));
    /* Deadline just before the wrap, now just after it. */
    EXPECT_TRUE(eos_timing_deadline_passed(1u, 0xFFFFFFFEu));

    /* The documented limit of validity: 2^31 - 1 ticks in the future is still "not yet",
     * 2^31 + 1 in the future is misread as "passed" (so never use such delays). */
    EXPECT_FALSE(eos_timing_deadline_passed(0u, 0x7FFFFFFFu));
    EXPECT_FALSE(eos_timing_deadline_passed(0u, 0x80000000u));
    EXPECT_TRUE(eos_timing_deadline_passed(0u, 0x80000001u));
    /* Up to 2^31 - 1 ticks late is still "passed". */
    EXPECT_TRUE(eos_timing_deadline_passed(0x7FFFFFFFu, 0u));
    EXPECT_FALSE(eos_timing_deadline_passed(0x80000000u, 0u));
}

TEST(compare_orders_instants)
{
    EXPECT_EQ_INT(0, eos_timing_compare(7u, 7u));
    EXPECT_EQ_INT(-1, eos_timing_compare(7u, 8u));
    EXPECT_EQ_INT(1, eos_timing_compare(8u, 7u));

    /* Across the wrap: 0xFFFFFFFF is one tick BEFORE 0. A raw `<` gets this wrong. */
    EXPECT_EQ_INT(-1, eos_timing_compare(UINT32_MAX, 0u));
    EXPECT_EQ_INT(1, eos_timing_compare(0u, UINT32_MAX));
    EXPECT_EQ_INT(-1, eos_timing_compare(0xFFFFFF00u, 0x00000100u));

    /* Largest orderable distance, then the ambiguous half-range point. */
    EXPECT_EQ_INT(1, eos_timing_compare(0x7FFFFFFFu, 0u));
    EXPECT_EQ_INT(-1, eos_timing_compare(0u, 0x7FFFFFFFu));
    EXPECT_EQ_INT(-1, eos_timing_compare(0x80000000u, 0u));
    EXPECT_EQ_INT(-1, eos_timing_compare(0u, 0x80000000u));
}

TEST(until_counts_down_to_zero)
{
    EXPECT_EQ_UINT(10u, eos_timing_until(90u, 100u));
    EXPECT_EQ_UINT(0u, eos_timing_until(100u, 100u));
    EXPECT_EQ_UINT(0u, eos_timing_until(150u, 100u));
    EXPECT_EQ_UINT(8u, eos_timing_until(0xFFFFFFFCu, 4u)); /* across the wrap */
}

/* Model: 64-bit time never wraps, so plain arithmetic on it is trivially right. */
TEST(tick_helpers_match_64bit_model_random)
{
    rng_seed(0xC0FFEE01u);
    for (int i = 0; i < 20000; i++) {
        const uint64_t base = ((uint64_t)rng_next() << 8) + rng_next();
        const uint64_t span = rng_next(); /* 0 .. 2^32 - 1: valid range of elapsed */
        const eos_timing_tick_t since = (eos_timing_tick_t)base;
        const eos_timing_tick_t now = (eos_timing_tick_t)(base + span);
        EXPECT_EQ_UINT(span, eos_timing_elapsed(now, since));

        const uint64_t gap = rng_next() & 0x7FFFFFFFu; /* < 2^31: valid range of ordering */
        const eos_timing_tick_t later = (eos_timing_tick_t)(base + gap);
        const int expected = (gap == 0u) ? 0 : 1;
        EXPECT_EQ_INT(expected, eos_timing_compare(later, since));
        EXPECT_EQ_INT(-expected, eos_timing_compare(since, later));
        EXPECT_TRUE(eos_timing_deadline_passed(later, since));
        EXPECT_EQ_UINT(gap, eos_timing_until(since, later));
        if (gap != 0u) {
            EXPECT_FALSE(eos_timing_deadline_passed(since, later));
        }
    }
}

/* ============================================================================================
 * Clock and fake clock
 * ========================================================================================== */

static eos_timing_tick_t constant_clock(void *ctx)
{
    return *(const eos_timing_tick_t *)ctx;
}

TEST(clock_init_and_read)
{
    eos_timing_clock_t clk;
    eos_timing_tick_t value = 1234u;
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_clock_init(NULL, constant_clock, &value));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_clock_init(&clk, NULL, &value));
    EXPECT_EQ_INT(EOS_OK, eos_timing_clock_init(&clk, constant_clock, &value));
    EXPECT_EQ_UINT(1234u, eos_timing_now(&clk));
    value = 99u;
    EXPECT_EQ_UINT(99u, eos_timing_now(&clk));

    EXPECT_EQ_UINT(0u, eos_timing_now(NULL));
    const eos_timing_clock_t unset = {NULL, NULL};
    EXPECT_EQ_UINT(0u, eos_timing_now(&unset));
}

TEST(fake_clock_moves_only_on_request)
{
    eos_timing_fake_t fake;
    eos_timing_clock_t clk;
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_fake_init(NULL, &clk, 0u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_fake_init(&fake, NULL, 0u));
    EXPECT_EQ_INT(EOS_OK, eos_timing_fake_init(&fake, &clk, 0xFFFFFFFEu));
    EXPECT_EQ_UINT(0xFFFFFFFEu, eos_timing_now(&clk));
    EXPECT_EQ_UINT(0xFFFFFFFEu, eos_timing_now(&clk)); /* reading does not advance it */

    eos_timing_fake_advance(&fake, 1u);
    EXPECT_EQ_UINT(UINT32_MAX, eos_timing_now(&clk));
    eos_timing_fake_advance(&fake, 1u); /* wraps like a real counter */
    EXPECT_EQ_UINT(0u, eos_timing_now(&clk));
    eos_timing_fake_advance(&fake, 0u);
    EXPECT_EQ_UINT(0u, eos_timing_now(&clk));
    eos_timing_fake_set(&fake, 77u);
    EXPECT_EQ_UINT(77u, eos_timing_now(&clk));

    /* NULL is ignored, not dereferenced. */
    eos_timing_fake_advance(NULL, 5u);
    eos_timing_fake_set(NULL, 5u);
    EXPECT_EQ_UINT(0u, eos_timing_fake_now(NULL));
}

/* ============================================================================================
 * Timeout
 * ========================================================================================== */

TEST(timeout_argument_errors)
{
    eos_timing_timeout_t t = {NULL, 0u, 0u, false};
    const eos_timing_clock_t unset = {NULL, NULL};
    clock_at(0u);
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_timeout_start(NULL, &g_clk, 10u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_timeout_start(&t, NULL, 10u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_timeout_start(&t, &unset, 10u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_timeout_restart(NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_timeout_restart(&t)); /* never started */

    /* A timeout that cannot be evaluated reports "expired" so a wait loop on it ends. */
    EXPECT_TRUE(eos_timing_timeout_expired(NULL));
    EXPECT_TRUE(eos_timing_timeout_expired(&t));
    EXPECT_EQ_UINT(0u, eos_timing_timeout_remaining(NULL));
    EXPECT_EQ_UINT(0u, eos_timing_timeout_remaining(&t));
}

TEST(timeout_expires_exactly_at_duration)
{
    eos_timing_timeout_t t;
    clock_at(1000u);
    ASSERT_EQ_INT(EOS_OK, eos_timing_timeout_start(&t, &g_clk, 50u));
    EXPECT_FALSE(eos_timing_timeout_expired(&t));
    EXPECT_EQ_UINT(50u, eos_timing_timeout_remaining(&t));

    eos_timing_fake_advance(&g_fake, 49u);
    EXPECT_FALSE(eos_timing_timeout_expired(&t));
    EXPECT_EQ_UINT(1u, eos_timing_timeout_remaining(&t));

    eos_timing_fake_advance(&g_fake, 1u);
    EXPECT_TRUE(eos_timing_timeout_expired(&t));
    EXPECT_EQ_UINT(0u, eos_timing_timeout_remaining(&t));

    eos_timing_fake_advance(&g_fake, 1000u);
    EXPECT_TRUE(eos_timing_timeout_expired(&t));
}

TEST(timeout_zero_duration_is_expired_at_once)
{
    eos_timing_timeout_t t;
    clock_at(5u);
    ASSERT_EQ_INT(EOS_OK, eos_timing_timeout_start(&t, &g_clk, 0u));
    EXPECT_TRUE(eos_timing_timeout_expired(&t));
    EXPECT_EQ_UINT(0u, eos_timing_timeout_remaining(&t));
}

TEST(timeout_restart_counts_from_now)
{
    eos_timing_timeout_t t;
    clock_at(0u);
    ASSERT_EQ_INT(EOS_OK, eos_timing_timeout_start(&t, &g_clk, 10u));
    eos_timing_fake_advance(&g_fake, 25u);
    EXPECT_TRUE(eos_timing_timeout_expired(&t));

    EXPECT_EQ_INT(EOS_OK, eos_timing_timeout_restart(&t)); /* also clears the latch */
    EXPECT_FALSE(eos_timing_timeout_expired(&t));
    EXPECT_EQ_UINT(10u, eos_timing_timeout_remaining(&t));
    eos_timing_fake_advance(&g_fake, 10u);
    EXPECT_TRUE(eos_timing_timeout_expired(&t));

    /* Starting again with other parameters is allowed at any time. */
    EXPECT_EQ_INT(EOS_OK, eos_timing_timeout_start(&t, &g_clk, 3u));
    EXPECT_EQ_UINT(3u, eos_timing_timeout_remaining(&t));
}

TEST(timeout_across_wrap)
{
    eos_timing_timeout_t t;
    clock_at(UINT32_MAX - 10u);
    ASSERT_EQ_INT(EOS_OK, eos_timing_timeout_start(&t, &g_clk, 100u));

    eos_timing_fake_advance(&g_fake, 10u); /* now == UINT32_MAX */
    EXPECT_FALSE(eos_timing_timeout_expired(&t));
    EXPECT_EQ_UINT(90u, eos_timing_timeout_remaining(&t));

    eos_timing_fake_advance(&g_fake, 1u); /* now == 0: the counter has wrapped */
    EXPECT_EQ_UINT(0u, eos_timing_now(&g_clk));
    EXPECT_FALSE(eos_timing_timeout_expired(&t));
    EXPECT_EQ_UINT(89u, eos_timing_timeout_remaining(&t));

    eos_timing_fake_advance(&g_fake, 88u);
    EXPECT_FALSE(eos_timing_timeout_expired(&t));
    eos_timing_fake_advance(&g_fake, 1u); /* now == 89 == start + 100 (mod 2^32) */
    EXPECT_TRUE(eos_timing_timeout_expired(&t));
}

TEST(timeout_longest_duration)
{
    eos_timing_timeout_t t;
    clock_at(12345u);
    ASSERT_EQ_INT(EOS_OK, eos_timing_timeout_start(&t, &g_clk, UINT32_MAX));
    eos_timing_fake_advance(&g_fake, UINT32_MAX - 1u);
    EXPECT_FALSE(eos_timing_timeout_expired(&t));
    EXPECT_EQ_UINT(1u, eos_timing_timeout_remaining(&t));
    eos_timing_fake_advance(&g_fake, 1u);
    EXPECT_TRUE(eos_timing_timeout_expired(&t));
}

/*
 * The bug the latch exists for. Without it, `elapsed >= duration` becomes false again once the
 * counter has gone all the way round to the start value: 50 ticks after the wrap-round the
 * elapsed time reads 50, less than the duration of 100.
 */
TEST(timeout_stays_expired_after_counter_comes_round)
{
    eos_timing_timeout_t t;
    clock_at(4000u);
    ASSERT_EQ_INT(EOS_OK, eos_timing_timeout_start(&t, &g_clk, 100u));
    eos_timing_fake_advance(&g_fake, 150u);
    EXPECT_TRUE(eos_timing_timeout_expired(&t)); /* seen once: latched */

    eos_timing_fake_set(&g_fake, 4000u + 50u); /* a whole 2^32 ticks later, plus 50 */
    EXPECT_TRUE(eos_timing_timeout_expired(&t));
    EXPECT_EQ_UINT(0u, eos_timing_timeout_remaining(&t));

    /* The latch must also catch an expiry observed on the exact tick of the deadline. */
    ASSERT_EQ_INT(EOS_OK, eos_timing_timeout_start(&t, &g_clk, 100u));
    eos_timing_fake_advance(&g_fake, 100u);
    EXPECT_TRUE(eos_timing_timeout_expired(&t));
    eos_timing_fake_advance(&g_fake, UINT32_MAX - 40u); /* 2^32 - 41 further: elapsed reads 59 */
    EXPECT_TRUE(eos_timing_timeout_expired(&t));
}

/* ============================================================================================
 * Software timers
 * ========================================================================================== */

#define FIRE_LOG_MAX 64u

/* What the callbacks record: which timer fired, in order. */
static struct fire_log {
    int ids[FIRE_LOG_MAX];
    size_t count;
} g_fired;

static void fire_log_clear(void)
{
    g_fired.count = 0u;
}

static void fire_log_add(int id)
{
    if (g_fired.count < FIRE_LOG_MAX) {
        g_fired.ids[g_fired.count] = id;
    }
    g_fired.count++;
}

/* Callback: `ctx` points at an int holding the timer's test id. */
static void log_id_cb(eos_timing_timer_t *timer, void *ctx)
{
    (void)timer;
    fire_log_add(*(const int *)ctx);
}

static eos_timing_timers_t g_timers;
static int g_id[4] = {0, 1, 2, 3}; /* not const: passed as the callbacks' void *ctx */
static eos_timing_timer_t g_t[4];

/* Fresh clock, empty set, four idle timers that log their index. */
static void timers_fixture(eos_timing_tick_t start)
{
    clock_at(start);
    (void)eos_timing_timers_init(&g_timers, &g_clk);
    for (size_t i = 0; i < EOS_ARRAY_LEN(g_t); i++) {
        (void)eos_timing_timer_init(&g_t[i], log_id_cb, &g_id[i]);
    }
    fire_log_clear();
}

/* Advance the fake clock and process; returns the number of callbacks. */
static size_t step(eos_timing_tick_t ticks)
{
    eos_timing_fake_advance(&g_fake, ticks);
    return eos_timing_timers_process(&g_timers);
}

TEST(timer_argument_errors)
{
    eos_timing_timers_t set;
    eos_timing_timers_t other;
    eos_timing_timer_t timer;
    eos_timing_timer_t blank = {NULL, NULL, NULL, NULL, 0u, 0u, 0u};
    const eos_timing_clock_t unset = {NULL, NULL};
    eos_timing_timers_t no_clock = {NULL, NULL, NULL, false};
    eos_timing_tick_t until = 0u;
    clock_at(0u);

    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_timers_init(NULL, &g_clk));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_timers_init(&set, NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_timers_init(&set, &unset));
    ASSERT_EQ_INT(EOS_OK, eos_timing_timers_init(&set, &g_clk));
    ASSERT_EQ_INT(EOS_OK, eos_timing_timers_init(&other, &g_clk));

    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_timer_init(NULL, log_id_cb, NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_timer_init(&timer, NULL, NULL));
    ASSERT_EQ_INT(EOS_OK, eos_timing_timer_init(&timer, log_id_cb, &g_id[0]));
    EXPECT_FALSE(eos_timing_timer_is_active(&timer));
    EXPECT_FALSE(eos_timing_timer_is_active(NULL));
    EXPECT_EQ_UINT(0u, eos_timing_timer_overruns(NULL));

    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_timer_start_once(NULL, &timer, 1u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_timer_start_once(&set, NULL, 1u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_timer_start_once(&no_clock, &timer, 1u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_timer_start_once(&set, &blank, 1u)); /* no callback */
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_timer_start_periodic(NULL, &timer, 1u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_timer_start_periodic(&set, NULL, 1u));

    EXPECT_EQ_INT(EOS_ERR_RANGE,
                  eos_timing_timer_start_once(&set, &timer, EOS_TIMING_TIMER_MAX_DELAY + 1u));
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_timing_timer_start_periodic(&set, &timer, 0u));
    EXPECT_EQ_INT(EOS_ERR_RANGE,
                  eos_timing_timer_start_periodic(&set, &timer, EOS_TIMING_TIMER_MAX_DELAY + 1u));
    EXPECT_FALSE(eos_timing_timer_is_active(&timer)); /* failed starts leave it idle */

    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_timer_stop(NULL, &timer));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_timer_stop(&set, NULL));
    EXPECT_EQ_INT(EOS_OK, eos_timing_timer_stop(&set, &timer)); /* idle: nothing to do */

    /* A timer active in one set cannot be started or stopped through another. */
    ASSERT_EQ_INT(EOS_OK, eos_timing_timer_start_once(&set, &timer, 5u));
    EXPECT_EQ_INT(EOS_ERR_STATE, eos_timing_timer_start_once(&other, &timer, 5u));
    EXPECT_EQ_INT(EOS_ERR_STATE, eos_timing_timer_start_periodic(&other, &timer, 5u));
    EXPECT_EQ_INT(EOS_ERR_STATE, eos_timing_timer_stop(&other, &timer));
    EXPECT_TRUE(eos_timing_timer_is_active(&timer));

    EXPECT_EQ_UINT(0u, eos_timing_timers_process(NULL));
    EXPECT_EQ_UINT(0u, eos_timing_timers_process(&no_clock));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_timers_next(NULL, &until));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_timers_next(&set, NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_timers_next(&no_clock, &until));
}

TEST(timer_one_shot_fires_once_at_its_deadline)
{
    timers_fixture(100u);
    ASSERT_EQ_INT(EOS_OK, eos_timing_timer_start_once(&g_timers, &g_t[0], 10u));
    EXPECT_TRUE(eos_timing_timer_is_active(&g_t[0]));

    EXPECT_EQ_UINT(0u, step(0u));
    EXPECT_EQ_UINT(0u, step(9u)); /* one tick early: nothing */
    EXPECT_EQ_UINT(1u, step(1u)); /* exactly at the deadline */
    EXPECT_EQ_UINT(1u, g_fired.count);
    EXPECT_EQ_INT(0, g_fired.ids[0]);
    EXPECT_FALSE(eos_timing_timer_is_active(&g_t[0]));

    EXPECT_EQ_UINT(0u, step(1000u)); /* a one-shot does not fire again */
    EXPECT_EQ_UINT(1u, g_fired.count);
}

TEST(timer_zero_delay_fires_on_next_process)
{
    timers_fixture(0u);
    ASSERT_EQ_INT(EOS_OK, eos_timing_timer_start_once(&g_timers, &g_t[1], 0u));
    EXPECT_EQ_UINT(1u, step(0u));
    EXPECT_EQ_INT(1, g_fired.ids[0]);
}

TEST(timer_maximum_delay_is_accepted_and_ordered)
{
    eos_timing_tick_t until = 0u;
    timers_fixture(0xF0000000u);
    ASSERT_EQ_INT(EOS_OK,
                  eos_timing_timer_start_once(&g_timers, &g_t[0], EOS_TIMING_TIMER_MAX_DELAY));
    ASSERT_EQ_INT(EOS_OK, eos_timing_timer_start_once(&g_timers, &g_t[1], 5u));
    ASSERT_EQ_INT(EOS_OK, eos_timing_timers_next(&g_timers, &until));
    EXPECT_EQ_UINT(5u, until); /* the near timer is first although the far one wraps past 0 */
    EXPECT_EQ_UINT(1u, step(5u));
    EXPECT_EQ_INT(1, g_fired.ids[0]);
    EXPECT_EQ_UINT(0u, step(EOS_TIMING_TIMER_MAX_DELAY - 6u));
    EXPECT_EQ_UINT(1u, step(1u));
    EXPECT_EQ_INT(0, g_fired.ids[1]);
}

TEST(timers_fire_in_deadline_order_and_ties_in_arming_order)
{
    timers_fixture(0u);
    ASSERT_EQ_INT(EOS_OK, eos_timing_timer_start_once(&g_timers, &g_t[0], 30u));
    ASSERT_EQ_INT(EOS_OK, eos_timing_timer_start_once(&g_timers, &g_t[1], 10u));
    ASSERT_EQ_INT(EOS_OK, eos_timing_timer_start_once(&g_timers, &g_t[2], 20u));
    ASSERT_EQ_INT(EOS_OK, eos_timing_timer_start_once(&g_timers, &g_t[3], 10u)); /* ties with 1 */

    EXPECT_EQ_UINT(4u, step(100u)); /* all four due in one call */
    ASSERT_EQ_UINT(4u, g_fired.count);
    EXPECT_EQ_INT(1, g_fired.ids[0]);
    EXPECT_EQ_INT(3, g_fired.ids[1]);
    EXPECT_EQ_INT(2, g_fired.ids[2]);
    EXPECT_EQ_INT(0, g_fired.ids[3]);
}

TEST(timer_restart_moves_the_deadline)
{
    timers_fixture(0u);
    ASSERT_EQ_INT(EOS_OK, eos_timing_timer_start_once(&g_timers, &g_t[0], 10u));
    (void)step(8u);
    /* "Kick" an inactivity timer: it now expires 10 ticks after the kick, not after the start. */
    ASSERT_EQ_INT(EOS_OK, eos_timing_timer_start_once(&g_timers, &g_t[0], 10u));
    EXPECT_EQ_UINT(0u, step(9u));
    EXPECT_EQ_UINT(1u, step(1u));
    EXPECT_EQ_UINT(1u, g_fired.count); /* and it is in the list once, not twice */
    EXPECT_EQ_UINT(0u, step(100u));
}

TEST(timer_stop_prevents_the_callback)
{
    timers_fixture(0u);
    ASSERT_EQ_INT(EOS_OK, eos_timing_timer_start_once(&g_timers, &g_t[0], 10u));
    ASSERT_EQ_INT(EOS_OK, eos_timing_timer_start_periodic(&g_timers, &g_t[1], 10u));
    ASSERT_EQ_INT(EOS_OK, eos_timing_timer_start_once(&g_timers, &g_t[2], 10u));
    EXPECT_EQ_INT(EOS_OK, eos_timing_timer_stop(&g_timers, &g_t[1])); /* middle of the list */
    EXPECT_EQ_INT(EOS_OK, eos_timing_timer_stop(&g_timers, &g_t[0])); /* head of the list */
    EXPECT_FALSE(eos_timing_timer_is_active(&g_t[0]));
    EXPECT_FALSE(eos_timing_timer_is_active(&g_t[1]));
    EXPECT_EQ_INT(EOS_OK, eos_timing_timer_stop(&g_timers, &g_t[1])); /* stopping twice is fine */

    EXPECT_EQ_UINT(1u, step(50u));
    EXPECT_EQ_INT(2, g_fired.ids[0]);

    /* A stopped timer can be started again. */
    ASSERT_EQ_INT(EOS_OK, eos_timing_timer_start_once(&g_timers, &g_t[0], 1u));
    EXPECT_EQ_UINT(1u, step(1u));
}

TEST(timer_periodic_fires_every_period)
{
    timers_fixture(1000u);
    ASSERT_EQ_INT(EOS_OK, eos_timing_timer_start_periodic(&g_timers, &g_t[0], 10u));
    size_t total = 0u;
    for (int tick = 1; tick <= 100; tick++) {
        const size_t fired = step(1u);
        /* Fires exactly on ticks 10, 20, ... 100 after the start and never in between. */
        EXPECT_EQ_UINT(((tick % 10) == 0) ? 1u : 0u, fired);
        total += fired;
    }
    EXPECT_EQ_UINT(10u, total);
    EXPECT_TRUE(eos_timing_timer_is_active(&g_t[0]));
    EXPECT_EQ_UINT(0u, eos_timing_timer_overruns(&g_t[0]));
}

/*
 * No drift: process() runs late by a few ticks every time, yet the deadlines stay on the
 * original grid (start + k * period). An implementation that re-arms with `now + period` would
 * slip by the lateness on every period and fire fewer times over the same span.
 */
TEST(timer_periodic_does_not_drift_when_serviced_late)
{
    eos_timing_tick_t until = 0u;
    timers_fixture(0u);
    ASSERT_EQ_INT(EOS_OK, eos_timing_timer_start_periodic(&g_timers, &g_t[0], 10u));

    EXPECT_EQ_UINT(1u, step(13u)); /* deadline 10, serviced at 13 */
    ASSERT_EQ_INT(EOS_OK, eos_timing_timers_next(&g_timers, &until));
    EXPECT_EQ_UINT(7u, until); /* next deadline is 20, not 23 */

    EXPECT_EQ_UINT(0u, step(6u));  /* t = 19 */
    EXPECT_EQ_UINT(1u, step(1u));  /* t = 20 */
    EXPECT_EQ_UINT(1u, step(19u)); /* t = 39: deadline 30, nine ticks late */
    EXPECT_EQ_UINT(1u, step(1u));  /* t = 40: still on the grid */
    EXPECT_EQ_UINT(0u, eos_timing_timer_overruns(&g_t[0]));

    /* Over 1000 ticks serviced every 7 ticks: exactly 100 expiries, none lost, none extra. */
    timers_fixture(0u);
    ASSERT_EQ_INT(EOS_OK, eos_timing_timer_start_periodic(&g_timers, &g_t[0], 10u));
    size_t total = 0u;
    while (eos_timing_now(&g_clk) < 1001u) {
        total += step(7u);
    }
    EXPECT_EQ_UINT(100u, total); /* the loop ends at t = 1001; deadline 1000 is the 100th */
    EXPECT_EQ_UINT(0u, eos_timing_timer_overruns(&g_t[0]));
}

/* The late-call policy: one callback, the missed periods counted, the phase kept. */
TEST(timer_periodic_late_call_does_not_burst)
{
    eos_timing_tick_t until = 0u;
    timers_fixture(0u);
    ASSERT_EQ_INT(EOS_OK, eos_timing_timer_start_periodic(&g_timers, &g_t[0], 10u));

    /* The main loop stalls: 10 deadlines (10, 20 ... 100) have passed by t = 105. */
    EXPECT_EQ_UINT(1u, step(105u));
    EXPECT_EQ_UINT(1u, g_fired.count);
    EXPECT_EQ_UINT(9u, eos_timing_timer_overruns(&g_t[0])); /* 10 passed, 1 delivered */

    ASSERT_EQ_INT(EOS_OK, eos_timing_timers_next(&g_timers, &until));
    EXPECT_EQ_UINT(5u, until); /* next deadline is 110: on the original grid, in the future */
    EXPECT_EQ_UINT(0u, step(0u)); /* a second call at the same instant fires nothing more */
    EXPECT_EQ_UINT(0u, step(4u));
    EXPECT_EQ_UINT(1u, step(1u));

    /* Late by exactly one period boundary: deadline 120 and 130 both passed at t = 130. */
    EXPECT_EQ_UINT(1u, step(20u));
    EXPECT_EQ_UINT(10u, eos_timing_timer_overruns(&g_t[0]));
    ASSERT_EQ_INT(EOS_OK, eos_timing_timers_next(&g_timers, &until));
    EXPECT_EQ_UINT(10u, until); /* strictly in the future: 140 */

    /* Restarting clears the overrun count. */
    ASSERT_EQ_INT(EOS_OK, eos_timing_timer_start_periodic(&g_timers, &g_t[0], 10u));
    EXPECT_EQ_UINT(0u, eos_timing_timer_overruns(&g_t[0]));
}

TEST(timer_overrun_counter_saturates)
{
    timers_fixture(0u);
    ASSERT_EQ_INT(EOS_OK, eos_timing_timer_start_periodic(&g_timers, &g_t[0], 1u));
    g_t[0].overruns = UINT32_MAX - 2u; /* white box: reaching this by waiting is impractical */
    EXPECT_EQ_UINT(1u, step(11u));     /* 10 periods skipped, room for only 2 */
    EXPECT_EQ_UINT(UINT32_MAX, eos_timing_timer_overruns(&g_t[0]));
    EXPECT_EQ_UINT(1u, step(11u));
    EXPECT_EQ_UINT(UINT32_MAX, eos_timing_timer_overruns(&g_t[0]));
}

TEST(timers_one_shot_and_periodic_across_wrap)
{
    eos_timing_tick_t until = 0u;
    timers_fixture(UINT32_MAX - 25u);
    ASSERT_EQ_INT(EOS_OK, eos_timing_timer_start_periodic(&g_timers, &g_t[0], 10u));
    ASSERT_EQ_INT(EOS_OK, eos_timing_timer_start_once(&g_timers, &g_t[1], 40u)); /* after wrap */
    ASSERT_EQ_INT(EOS_OK, eos_timing_timer_start_once(&g_timers, &g_t[2], 20u)); /* before wrap */

    /* The list must order by time, not by raw value: the one-shot at raw tick 14 (after the
     * wrap) is later than the timers at raw ticks 0xFFFFFFF0 and 0xFFFFFFFA. */
    ASSERT_EQ_INT(EOS_OK, eos_timing_timers_next(&g_timers, &until));
    EXPECT_EQ_UINT(10u, until);

    size_t periodic_fires = 0u;
    for (int tick = 1; tick <= 60; tick++) {
        fire_log_clear();
        const size_t fired = step(1u);
        size_t expected = ((tick % 10) == 0) ? 1u : 0u;
        if ((tick == 20) || (tick == 40)) {
            expected++;
        }
        EXPECT_EQ_UINT(expected, fired);
        for (size_t i = 0; (i < g_fired.count) && (i < FIRE_LOG_MAX); i++) {
            if (g_fired.ids[i] == 0) {
                periodic_fires++;
            }
        }
        if (tick == 26) {
            EXPECT_EQ_UINT(0u, eos_timing_now(&g_clk)); /* this step crossed UINT32_MAX -> 0 */
        }
    }
    EXPECT_EQ_UINT(6u, periodic_fires);
    EXPECT_EQ_UINT(34u, eos_timing_now(&g_clk));
    EXPECT_EQ_UINT(0u, eos_timing_timer_overruns(&g_t[0]));
    EXPECT_FALSE(eos_timing_timer_is_active(&g_t[1]));
    EXPECT_FALSE(eos_timing_timer_is_active(&g_t[2]));
}

TEST(timer_late_call_across_wrap_keeps_phase)
{
    eos_timing_tick_t until = 0u;
    timers_fixture(UINT32_MAX - 4u); /* deadlines at start + 10, + 20, ... */
    ASSERT_EQ_INT(EOS_OK, eos_timing_timer_start_periodic(&g_timers, &g_t[0], 10u));
    EXPECT_EQ_UINT(1u, step(57u)); /* stalled across the wrap: 5 deadlines passed */
    EXPECT_EQ_UINT(4u, eos_timing_timer_overruns(&g_t[0]));
    ASSERT_EQ_INT(EOS_OK, eos_timing_timers_next(&g_timers, &until));
    EXPECT_EQ_UINT(3u, until); /* start + 60 */
}

TEST(timers_next_reports_time_to_earliest)
{
    eos_timing_tick_t until = 999u;
    timers_fixture(50u);
    EXPECT_EQ_INT(EOS_ERR_EMPTY, eos_timing_timers_next(&g_timers, &until));
    EXPECT_EQ_UINT(999u, until); /* untouched when empty */

    ASSERT_EQ_INT(EOS_OK, eos_timing_timer_start_once(&g_timers, &g_t[0], 30u));
    ASSERT_EQ_INT(EOS_OK, eos_timing_timer_start_once(&g_timers, &g_t[1], 12u));
    ASSERT_EQ_INT(EOS_OK, eos_timing_timers_next(&g_timers, &until));
    EXPECT_EQ_UINT(12u, until);

    eos_timing_fake_advance(&g_fake, 20u); /* overdue but not yet processed */
    ASSERT_EQ_INT(EOS_OK, eos_timing_timers_next(&g_timers, &until));
    EXPECT_EQ_UINT(0u, until);

    (void)eos_timing_timers_process(&g_timers);
    ASSERT_EQ_INT(EOS_OK, eos_timing_timers_next(&g_timers, &until));
    EXPECT_EQ_UINT(10u, until);
    (void)step(10u);
    EXPECT_EQ_INT(EOS_ERR_EMPTY, eos_timing_timers_next(&g_timers, &until));
}

/* ---- callbacks that change the set while it is being processed ------------------------------ */

static void stop_self_cb(eos_timing_timer_t *timer, void *ctx)
{
    (void)ctx;
    fire_log_add(100);
    EXPECT_TRUE(eos_timing_timer_is_active(timer)); /* periodic: already re-armed */
    EXPECT_EQ_INT(EOS_OK, eos_timing_timer_stop(&g_timers, timer));
}

TEST(timer_callback_may_stop_its_own_periodic_timer)
{
    eos_timing_timer_t timer;
    timers_fixture(0u);
    ASSERT_EQ_INT(EOS_OK, eos_timing_timer_init(&timer, stop_self_cb, NULL));
    ASSERT_EQ_INT(EOS_OK, eos_timing_timer_start_periodic(&g_timers, &timer, 5u));
    EXPECT_EQ_UINT(1u, step(5u));
    EXPECT_FALSE(eos_timing_timer_is_active(&timer));
    EXPECT_EQ_UINT(0u, step(50u));
    EXPECT_EQ_UINT(1u, g_fired.count);
}

static int g_restart_budget;

static void restart_self_cb(eos_timing_timer_t *timer, void *ctx)
{
    (void)ctx;
    fire_log_add(200);
    EXPECT_FALSE(eos_timing_timer_is_active(timer)); /* one-shot: already idle */
    if (g_restart_budget > 0) {
        g_restart_budget--;
        /* Delay 0 means "due now". It must wait for the NEXT process call, otherwise a callback
         * that keeps re-arming itself would trap process() in an endless loop. */
        EXPECT_EQ_INT(EOS_OK, eos_timing_timer_start_once(&g_timers, timer, 0u));
    }
}

TEST(timer_started_by_a_callback_waits_for_the_next_process_call)
{
    eos_timing_timer_t timer;
    timers_fixture(0u);
    ASSERT_EQ_INT(EOS_OK, eos_timing_timer_init(&timer, restart_self_cb, NULL));
    g_restart_budget = 3;
    ASSERT_EQ_INT(EOS_OK, eos_timing_timer_start_once(&g_timers, &timer, 0u));
    EXPECT_EQ_UINT(1u, step(0u)); /* one callback per call although it re-armed with delay 0 */
    EXPECT_EQ_UINT(1u, step(0u));
    EXPECT_EQ_UINT(1u, step(0u));
    EXPECT_EQ_UINT(1u, step(0u));
    EXPECT_EQ_UINT(0u, step(0u)); /* budget used up: it did not re-arm */
    EXPECT_EQ_UINT(4u, g_fired.count);
}

/* First of two timers due in the same call stops (or restarts) the second one. */
static eos_timing_timer_t *g_victim;
static bool g_restart_victim;

static void meddle_cb(eos_timing_timer_t *timer, void *ctx)
{
    (void)timer;
    (void)ctx;
    fire_log_add(300);
    if (g_restart_victim) {
        EXPECT_EQ_INT(EOS_OK, eos_timing_timer_start_once(&g_timers, g_victim, 50u));
    } else {
        EXPECT_EQ_INT(EOS_OK, eos_timing_timer_stop(&g_timers, g_victim));
    }
}

TEST(timer_callback_may_stop_a_timer_that_is_due_in_the_same_call)
{
    eos_timing_timer_t meddler;
    timers_fixture(0u);
    ASSERT_EQ_INT(EOS_OK, eos_timing_timer_init(&meddler, meddle_cb, NULL));
    g_victim = &g_t[2];
    g_restart_victim = false;
    ASSERT_EQ_INT(EOS_OK, eos_timing_timer_start_once(&g_timers, &meddler, 10u));
    ASSERT_EQ_INT(EOS_OK, eos_timing_timer_start_once(&g_timers, &g_t[2], 10u)); /* fires second */
    ASSERT_EQ_INT(EOS_OK, eos_timing_timer_start_once(&g_timers, &g_t[3], 10u)); /* fires third */

    EXPECT_EQ_UINT(2u, step(10u)); /* the stopped timer's callback did not run */
    ASSERT_EQ_UINT(2u, g_fired.count);
    EXPECT_EQ_INT(300, g_fired.ids[0]);
    EXPECT_EQ_INT(3, g_fired.ids[1]);
    EXPECT_FALSE(eos_timing_timer_is_active(&g_t[2]));
}

TEST(timer_callback_may_restart_a_timer_that_is_due_in_the_same_call)
{
    eos_timing_timer_t meddler;
    timers_fixture(0u);
    ASSERT_EQ_INT(EOS_OK, eos_timing_timer_init(&meddler, meddle_cb, NULL));
    g_victim = &g_t[2];
    g_restart_victim = true;
    ASSERT_EQ_INT(EOS_OK, eos_timing_timer_start_once(&g_timers, &meddler, 10u));
    ASSERT_EQ_INT(EOS_OK, eos_timing_timer_start_once(&g_timers, &g_t[2], 10u));

    EXPECT_EQ_UINT(1u, step(10u)); /* victim was pushed out by 50 ticks before it could fire */
    EXPECT_TRUE(eos_timing_timer_is_active(&g_t[2]));
    EXPECT_EQ_UINT(0u, step(49u));
    EXPECT_EQ_UINT(1u, step(1u));
    EXPECT_EQ_INT(2, g_fired.ids[1]);
}

static size_t g_nested_result;

static void nested_process_cb(eos_timing_timer_t *timer, void *ctx)
{
    (void)timer;
    (void)ctx;
    fire_log_add(400);
    g_nested_result = eos_timing_timers_process(&g_timers);
}

TEST(timer_nested_process_call_does_nothing)
{
    eos_timing_timer_t timer;
    timers_fixture(0u);
    ASSERT_EQ_INT(EOS_OK, eos_timing_timer_init(&timer, nested_process_cb, NULL));
    ASSERT_EQ_INT(EOS_OK, eos_timing_timer_start_once(&g_timers, &timer, 1u));
    ASSERT_EQ_INT(EOS_OK, eos_timing_timer_start_once(&g_timers, &g_t[0], 1u));
    g_nested_result = 99u;
    EXPECT_EQ_UINT(2u, step(1u));
    EXPECT_EQ_UINT(0u, g_nested_result);
    ASSERT_EQ_UINT(2u, g_fired.count); /* the outer call still fired both, in order */
    EXPECT_EQ_INT(400, g_fired.ids[0]);
    EXPECT_EQ_INT(0, g_fired.ids[1]);
    EXPECT_EQ_UINT(0u, step(0u)); /* and the guard was released afterwards */
    ASSERT_EQ_INT(EOS_OK, eos_timing_timer_start_once(&g_timers, &g_t[0], 0u));
    EXPECT_EQ_UINT(1u, step(0u));
}

/* ---- randomized comparison against a 64-bit model ------------------------------------------- */

#define MODEL_TIMERS 6u

/* The model keeps absolute 64-bit deadlines, which never wrap, and sorts by brute force. */
struct model_timer {
    bool active;
    uint64_t deadline;
    uint64_t period;   /* 0 = one-shot */
    uint64_t order;    /* arming sequence number: breaks ties between equal deadlines */
    uint64_t overruns;
};

static struct model_timer g_model[MODEL_TIMERS];
static uint64_t g_model_order;
static int g_model_fired[MODEL_TIMERS];
static size_t g_model_fired_count;

static void model_arm(size_t i, uint64_t now, uint64_t delay, uint64_t period)
{
    g_model[i].active = true;
    g_model[i].deadline = now + delay;
    g_model[i].period = period;
    g_model[i].order = g_model_order++;
    g_model[i].overruns = 0u;
}

/* Index of the due timer that must fire next, or MODEL_TIMERS when none is due. */
static size_t model_pick_due(uint64_t now, const bool *done)
{
    size_t best = MODEL_TIMERS;
    for (size_t i = 0; i < MODEL_TIMERS; i++) {
        if (!g_model[i].active || done[i] || (g_model[i].deadline > now)) {
            continue;
        }
        if ((best == MODEL_TIMERS) || (g_model[i].deadline < g_model[best].deadline) ||
            ((g_model[i].deadline == g_model[best].deadline) &&
             (g_model[i].order < g_model[best].order))) {
            best = i;
        }
    }
    return best;
}

static void model_process(uint64_t now)
{
    bool done[MODEL_TIMERS] = {false};
    g_model_fired_count = 0u;
    for (;;) {
        const size_t i = model_pick_due(now, done);
        if (i == MODEL_TIMERS) {
            break;
        }
        done[i] = true; /* each timer fires at most once per call */
        if (g_model[i].period != 0u) {
            const uint64_t skipped = (now - g_model[i].deadline) / g_model[i].period;
            g_model[i].overruns += skipped;
            g_model[i].deadline += (skipped + 1u) * g_model[i].period;
            g_model[i].order = g_model_order++;
        } else {
            g_model[i].active = false;
        }
        g_model_fired[g_model_fired_count++] = (int)i;
    }
}

TEST(timers_match_64bit_model_random)
{
    static int ids[MODEL_TIMERS] = {0, 1, 2, 3, 4, 5};
    eos_timing_timer_t timers[MODEL_TIMERS];
    uint64_t now64 = UINT64_C(0xFFFFF000); /* 4096 ticks before the first 32-bit wrap */
    unsigned wraps = 0u;

    rng_seed(0x5EED1234u);
    clock_at((eos_timing_tick_t)now64);
    ASSERT_EQ_INT(EOS_OK, eos_timing_timers_init(&g_timers, &g_clk));
    g_model_order = 0u;
    for (size_t i = 0; i < MODEL_TIMERS; i++) {
        ASSERT_EQ_INT(EOS_OK, eos_timing_timer_init(&timers[i], log_id_cb, &ids[i]));
        g_model[i].active = false;
        g_model[i].overruns = 0u;
    }

    for (int iteration = 0; iteration < 30000; iteration++) {
        const size_t i = rng_below(MODEL_TIMERS);
        const uint32_t action = rng_below(100u);
        if (action < 12u) {
            const uint32_t delay = rng_below(200u);
            ASSERT_EQ_INT(EOS_OK, eos_timing_timer_start_once(&g_timers, &timers[i], delay));
            model_arm(i, now64, delay, 0u);
        } else if (action < 20u) {
            const uint32_t period = 1u + rng_below(60u);
            ASSERT_EQ_INT(EOS_OK, eos_timing_timer_start_periodic(&g_timers, &timers[i], period));
            model_arm(i, now64, period, period);
        } else if (action < 26u) {
            ASSERT_EQ_INT(EOS_OK, eos_timing_timer_stop(&g_timers, &timers[i]));
            g_model[i].active = false;
        } else {
            /* Mostly small steps; sometimes a stall; rarely a jump of 2^29 ticks, which is what
             * carries the 32-bit clock through several complete wraparounds in this test. */
            uint64_t advance = rng_below(25u);
            if (action >= 98u) {
                advance = UINT64_C(0x20000000) + rng_below(1000u);
            } else if (action >= 94u) {
                advance = rng_below(3000u);
            }
            if (((now64 + advance) >> 32) != (now64 >> 32)) {
                wraps++;
            }
            now64 += advance;
            eos_timing_fake_set(&g_fake, (eos_timing_tick_t)now64);

            fire_log_clear();
            const size_t fired = eos_timing_timers_process(&g_timers);
            model_process(now64);
            ASSERT_EQ_UINT(g_model_fired_count, fired);
            ASSERT_EQ_UINT(g_model_fired_count, g_fired.count);
            for (size_t k = 0; k < fired; k++) {
                ASSERT_EQ_INT(g_model_fired[k], g_fired.ids[k]);
            }
        }

        /* After every operation the observable state must agree with the model. */
        uint64_t earliest = UINT64_MAX;
        for (size_t k = 0; k < MODEL_TIMERS; k++) {
            ASSERT_EQ_INT(g_model[k].active, eos_timing_timer_is_active(&timers[k]));
            if (g_model[k].active) {
                ASSERT_EQ_UINT(g_model[k].overruns, eos_timing_timer_overruns(&timers[k]));
                if (g_model[k].deadline < earliest) {
                    earliest = g_model[k].deadline;
                }
            }
        }
        eos_timing_tick_t until = 0u;
        if (earliest == UINT64_MAX) {
            ASSERT_EQ_INT(EOS_ERR_EMPTY, eos_timing_timers_next(&g_timers, &until));
        } else {
            ASSERT_EQ_INT(EOS_OK, eos_timing_timers_next(&g_timers, &until));
            ASSERT_EQ_UINT((earliest > now64) ? (earliest - now64) : 0u, until);
        }
    }
    EXPECT_TRUE(wraps >= 3u); /* the run really did cross UINT32_MAX several times */
}

/* ============================================================================================
 * Stopwatch
 * ========================================================================================== */

TEST(stopwatch_argument_and_state_errors)
{
    eos_timing_stopwatch_t sw;
    eos_timing_stopwatch_t blank = {NULL, 0u, 0u, 0u, 0u, 0u, 0u, false};
    eos_timing_stats_t stats;
    const eos_timing_clock_t unset = {NULL, NULL};
    clock_at(0u);

    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_stopwatch_init(NULL, &g_clk));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_stopwatch_init(&sw, NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_stopwatch_init(&sw, &unset));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_stopwatch_start(NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_stopwatch_start(&blank));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_stopwatch_stop(NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_stopwatch_stop(&blank));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_stopwatch_record(NULL, 1u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_stopwatch_record(&blank, 1u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_stopwatch_reset(NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_stopwatch_reset(&blank));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_stopwatch_stats(NULL, &stats));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_stopwatch_stats(&blank, &stats));

    ASSERT_EQ_INT(EOS_OK, eos_timing_stopwatch_init(&sw, &g_clk));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_stopwatch_stats(&sw, NULL));
    EXPECT_EQ_INT(EOS_ERR_EMPTY, eos_timing_stopwatch_stats(&sw, &stats)); /* no samples yet */
    EXPECT_EQ_INT(EOS_ERR_STATE, eos_timing_stopwatch_stop(&sw));          /* never started */

    ASSERT_EQ_INT(EOS_OK, eos_timing_stopwatch_start(&sw));
    ASSERT_EQ_INT(EOS_OK, eos_timing_stopwatch_stop(&sw));
    EXPECT_EQ_INT(EOS_ERR_STATE, eos_timing_stopwatch_stop(&sw)); /* stop twice */
}

TEST(stopwatch_tracks_last_min_max_mean)
{
    static const eos_timing_tick_t durations[] = {30u, 10u, 50u, 20u};
    eos_timing_stopwatch_t sw;
    eos_timing_stats_t stats;
    clock_at(500u);
    ASSERT_EQ_INT(EOS_OK, eos_timing_stopwatch_init(&sw, &g_clk));

    for (size_t i = 0; i < EOS_ARRAY_LEN(durations); i++) {
        ASSERT_EQ_INT(EOS_OK, eos_timing_stopwatch_start(&sw));
        eos_timing_fake_advance(&g_fake, durations[i]);
        ASSERT_EQ_INT(EOS_OK, eos_timing_stopwatch_stop(&sw));
        eos_timing_fake_advance(&g_fake, 1000u); /* time outside start/stop is not counted */
    }
    ASSERT_EQ_INT(EOS_OK, eos_timing_stopwatch_stats(&sw, &stats));
    EXPECT_EQ_UINT(4u, stats.count);
    EXPECT_EQ_UINT(20u, stats.last);
    EXPECT_EQ_UINT(10u, stats.min);
    EXPECT_EQ_UINT(50u, stats.max);
    EXPECT_EQ_UINT(28u, stats.mean); /* 110 / 4 = 27.5, rounded to nearest */
}

TEST(stopwatch_single_and_zero_length_samples)
{
    eos_timing_stopwatch_t sw;
    eos_timing_stats_t stats;
    clock_at(0u);
    ASSERT_EQ_INT(EOS_OK, eos_timing_stopwatch_init(&sw, &g_clk));

    ASSERT_EQ_INT(EOS_OK, eos_timing_stopwatch_record(&sw, 7u));
    ASSERT_EQ_INT(EOS_OK, eos_timing_stopwatch_stats(&sw, &stats));
    EXPECT_EQ_UINT(1u, stats.count);
    EXPECT_EQ_UINT(7u, stats.last);
    EXPECT_EQ_UINT(7u, stats.min); /* the first sample sets min, it does not stay at 0 */
    EXPECT_EQ_UINT(7u, stats.max);
    EXPECT_EQ_UINT(7u, stats.mean);

    /* Shorter than one tick measures as 0 - a valid sample, and the new minimum. */
    ASSERT_EQ_INT(EOS_OK, eos_timing_stopwatch_start(&sw));
    ASSERT_EQ_INT(EOS_OK, eos_timing_stopwatch_stop(&sw));
    ASSERT_EQ_INT(EOS_OK, eos_timing_stopwatch_stats(&sw, &stats));
    EXPECT_EQ_UINT(0u, stats.last);
    EXPECT_EQ_UINT(0u, stats.min);
    EXPECT_EQ_UINT(7u, stats.max);
    EXPECT_EQ_UINT(4u, stats.mean); /* 7 / 2 = 3.5 rounds to 4 */

    /* Mean rounding down: (7 + 0 + 0) / 3 = 2.33 -> 2. */
    ASSERT_EQ_INT(EOS_OK, eos_timing_stopwatch_record(&sw, 0u));
    ASSERT_EQ_INT(EOS_OK, eos_timing_stopwatch_stats(&sw, &stats));
    EXPECT_EQ_UINT(2u, stats.mean);
}

TEST(stopwatch_restart_and_reset)
{
    eos_timing_stopwatch_t sw;
    eos_timing_stats_t stats;
    clock_at(0u);
    ASSERT_EQ_INT(EOS_OK, eos_timing_stopwatch_init(&sw, &g_clk));

    /* Starting again while running measures from the second start. */
    ASSERT_EQ_INT(EOS_OK, eos_timing_stopwatch_start(&sw));
    eos_timing_fake_advance(&g_fake, 100u);
    ASSERT_EQ_INT(EOS_OK, eos_timing_stopwatch_start(&sw));
    eos_timing_fake_advance(&g_fake, 5u);
    ASSERT_EQ_INT(EOS_OK, eos_timing_stopwatch_stop(&sw));
    ASSERT_EQ_INT(EOS_OK, eos_timing_stopwatch_stats(&sw, &stats));
    EXPECT_EQ_UINT(1u, stats.count);
    EXPECT_EQ_UINT(5u, stats.last);

    /* Reset drops the samples and the measurement in progress. */
    ASSERT_EQ_INT(EOS_OK, eos_timing_stopwatch_start(&sw));
    ASSERT_EQ_INT(EOS_OK, eos_timing_stopwatch_reset(&sw));
    EXPECT_EQ_INT(EOS_ERR_EMPTY, eos_timing_stopwatch_stats(&sw, &stats));
    EXPECT_EQ_INT(EOS_ERR_STATE, eos_timing_stopwatch_stop(&sw));
    ASSERT_EQ_INT(EOS_OK, eos_timing_stopwatch_record(&sw, 9u)); /* still usable */
    ASSERT_EQ_INT(EOS_OK, eos_timing_stopwatch_stats(&sw, &stats));
    EXPECT_EQ_UINT(9u, stats.min);
}

TEST(stopwatch_across_wrap)
{
    eos_timing_stopwatch_t sw;
    eos_timing_stats_t stats;
    clock_at(UINT32_MAX - 2u);
    ASSERT_EQ_INT(EOS_OK, eos_timing_stopwatch_init(&sw, &g_clk));
    ASSERT_EQ_INT(EOS_OK, eos_timing_stopwatch_start(&sw));
    eos_timing_fake_advance(&g_fake, 10u); /* start at 0xFFFFFFFD, stop at 0x00000007 */
    EXPECT_EQ_UINT(7u, eos_timing_now(&g_clk));
    ASSERT_EQ_INT(EOS_OK, eos_timing_stopwatch_stop(&sw));
    ASSERT_EQ_INT(EOS_OK, eos_timing_stopwatch_stats(&sw, &stats));
    EXPECT_EQ_UINT(10u, stats.last);
    EXPECT_EQ_UINT(10u, stats.mean);
}

TEST(stopwatch_large_samples_use_64bit_sum)
{
    eos_timing_stopwatch_t sw;
    eos_timing_stats_t stats;
    clock_at(0u);
    ASSERT_EQ_INT(EOS_OK, eos_timing_stopwatch_init(&sw, &g_clk));
    /* Three samples whose sum (about 1.2e10) does not fit in 32 bits. */
    ASSERT_EQ_INT(EOS_OK, eos_timing_stopwatch_record(&sw, UINT32_MAX));
    ASSERT_EQ_INT(EOS_OK, eos_timing_stopwatch_record(&sw, UINT32_MAX));
    ASSERT_EQ_INT(EOS_OK, eos_timing_stopwatch_record(&sw, UINT32_MAX - 3u));
    ASSERT_EQ_INT(EOS_OK, eos_timing_stopwatch_stats(&sw, &stats));
    EXPECT_EQ_UINT(UINT32_MAX - 1u, stats.mean);
    EXPECT_EQ_UINT(UINT32_MAX - 3u, stats.min);
    EXPECT_EQ_UINT(UINT32_MAX, stats.max);
}

TEST(stopwatch_count_saturates_and_mean_freezes)
{
    eos_timing_stopwatch_t sw;
    eos_timing_stats_t stats;
    clock_at(0u);
    ASSERT_EQ_INT(EOS_OK, eos_timing_stopwatch_init(&sw, &g_clk));
    ASSERT_EQ_INT(EOS_OK, eos_timing_stopwatch_record(&sw, 10u));
    /* White box: pretend UINT32_MAX - 1 samples of 10 ticks were recorded. Recording that many
     * for real would take minutes. */
    sw.count = UINT32_MAX - 1u;
    sw.total = (uint64_t)(UINT32_MAX - 1u) * 10u;

    ASSERT_EQ_INT(EOS_OK, eos_timing_stopwatch_record(&sw, 10u)); /* reaches UINT32_MAX */
    ASSERT_EQ_INT(EOS_OK, eos_timing_stopwatch_record(&sw, 5000u)); /* not counted in the mean */
    ASSERT_EQ_INT(EOS_OK, eos_timing_stopwatch_record(&sw, 2u));
    ASSERT_EQ_INT(EOS_OK, eos_timing_stopwatch_stats(&sw, &stats));
    EXPECT_EQ_UINT(UINT32_MAX, stats.count);
    EXPECT_EQ_UINT(10u, stats.mean);
    EXPECT_EQ_UINT(2u, stats.last); /* last, min and max keep following the samples */
    EXPECT_EQ_UINT(2u, stats.min);
    EXPECT_EQ_UINT(5000u, stats.max);
}

TEST(stopwatch_matches_model_random)
{
    eos_timing_stopwatch_t sw;
    eos_timing_stats_t stats;
    uint64_t sum = 0u;
    uint32_t count = 0u;
    eos_timing_tick_t min = UINT32_MAX;
    eos_timing_tick_t max = 0u;

    rng_seed(0x0BADF00Du);
    clock_at(0xFFFF0000u); /* the run of start/stop pairs crosses the wrap many times */
    ASSERT_EQ_INT(EOS_OK, eos_timing_stopwatch_init(&sw, &g_clk));
    for (int i = 0; i < 5000; i++) {
        const eos_timing_tick_t duration = (rng_below(10u) == 0u) ? rng_next() : rng_below(500u);
        eos_timing_fake_advance(&g_fake, rng_next()); /* arbitrary gap between measurements */
        ASSERT_EQ_INT(EOS_OK, eos_timing_stopwatch_start(&sw));
        eos_timing_fake_advance(&g_fake, duration);
        ASSERT_EQ_INT(EOS_OK, eos_timing_stopwatch_stop(&sw));

        sum += duration;
        count++;
        min = EOS_MIN(min, duration);
        max = EOS_MAX(max, duration);
        ASSERT_EQ_INT(EOS_OK, eos_timing_stopwatch_stats(&sw, &stats));
        ASSERT_EQ_UINT(count, stats.count);
        ASSERT_EQ_UINT(duration, stats.last);
        ASSERT_EQ_UINT(min, stats.min);
        ASSERT_EQ_UINT(max, stats.max);
        /* Model mean: integer quotient and remainder, rounded half up, no shared formula. */
        const uint64_t quotient = sum / count;
        const uint64_t remainder = sum % count;
        const uint64_t rounded = quotient + (((remainder * 2u) >= count) ? 1u : 0u);
        ASSERT_EQ_UINT(rounded, stats.mean);
    }
}

/* ============================================================================================
 * Token bucket
 * ========================================================================================== */

TEST(bucket_argument_errors)
{
    eos_timing_bucket_t bucket;
    eos_timing_bucket_t blank = {NULL, 0u, 0u, 0u, 0u, 0u};
    const eos_timing_clock_t unset = {NULL, NULL};
    clock_at(0u);

    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_bucket_init(NULL, &g_clk, 1u, 1u, 1u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_bucket_init(&bucket, NULL, 1u, 1u, 1u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_bucket_init(&bucket, &unset, 1u, 1u, 1u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_bucket_init(&bucket, &g_clk, 0u, 1u, 1u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_bucket_init(&bucket, &g_clk, 1u, 0u, 1u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_bucket_init(&bucket, &g_clk, 1u, 1u, 0u));

    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_bucket_take(NULL, 1u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_timing_bucket_take(&blank, 1u));
    EXPECT_EQ_UINT(0u, eos_timing_bucket_available(NULL));
    EXPECT_EQ_UINT(0u, eos_timing_bucket_available(&blank));
}

TEST(bucket_starts_full_and_allows_a_burst)
{
    eos_timing_bucket_t bucket;
    clock_at(0u);
    ASSERT_EQ_INT(EOS_OK, eos_timing_bucket_init(&bucket, &g_clk, 5u, 1u, 100u));
    EXPECT_EQ_UINT(5u, eos_timing_bucket_available(&bucket));

    for (int i = 0; i < 5; i++) {
        EXPECT_EQ_INT(EOS_OK, eos_timing_bucket_take(&bucket, 1u)); /* burst of `capacity` */
    }
    EXPECT_EQ_INT(EOS_ERR_AGAIN, eos_timing_bucket_take(&bucket, 1u));
    EXPECT_EQ_UINT(0u, eos_timing_bucket_available(&bucket));
    EXPECT_EQ_INT(EOS_OK, eos_timing_bucket_take(&bucket, 0u)); /* nothing asked, always granted */
}

TEST(bucket_take_is_all_or_nothing)
{
    eos_timing_bucket_t bucket;
    clock_at(0u);
    ASSERT_EQ_INT(EOS_OK, eos_timing_bucket_init(&bucket, &g_clk, 10u, 1u, 10u));
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_timing_bucket_take(&bucket, 11u)); /* can never succeed */
    EXPECT_EQ_INT(EOS_OK, eos_timing_bucket_take(&bucket, 7u));
    EXPECT_EQ_INT(EOS_ERR_AGAIN, eos_timing_bucket_take(&bucket, 4u));
    EXPECT_EQ_UINT(3u, eos_timing_bucket_available(&bucket)); /* the failed take took nothing */
    EXPECT_EQ_INT(EOS_OK, eos_timing_bucket_take(&bucket, 3u));
    EXPECT_EQ_INT(EOS_OK, eos_timing_bucket_take(&bucket, 0u));
}

TEST(bucket_refills_on_period_boundaries_and_keeps_the_remainder)
{
    eos_timing_bucket_t bucket;
    clock_at(1000u);
    ASSERT_EQ_INT(EOS_OK, eos_timing_bucket_init(&bucket, &g_clk, 4u, 2u, 10u));
    ASSERT_EQ_INT(EOS_OK, eos_timing_bucket_take(&bucket, 4u)); /* empty it */

    eos_timing_fake_advance(&g_fake, 9u);
    EXPECT_EQ_UINT(0u, eos_timing_bucket_available(&bucket)); /* one tick short of a period */
    eos_timing_fake_advance(&g_fake, 1u);
    EXPECT_EQ_UINT(2u, eos_timing_bucket_available(&bucket));

    /* 7 ticks into the next period, polled; the 7 ticks must not be forgotten. */
    eos_timing_fake_advance(&g_fake, 7u);
    EXPECT_EQ_UINT(2u, eos_timing_bucket_available(&bucket));
    eos_timing_fake_advance(&g_fake, 3u);
    EXPECT_EQ_UINT(4u, eos_timing_bucket_available(&bucket));

    /* Polled every 3 ticks for 300 ticks: exactly 30 refills are earned, not fewer. */
    ASSERT_EQ_INT(EOS_OK, eos_timing_bucket_init(&bucket, &g_clk, 1000u, 1u, 10u));
    ASSERT_EQ_INT(EOS_OK, eos_timing_bucket_take(&bucket, 1000u));
    for (int i = 0; i < 100; i++) {
        eos_timing_fake_advance(&g_fake, 3u);
        (void)eos_timing_bucket_available(&bucket);
    }
    EXPECT_EQ_UINT(30u, eos_timing_bucket_available(&bucket));
}

TEST(bucket_never_exceeds_capacity)
{
    eos_timing_bucket_t bucket;
    clock_at(0u);
    ASSERT_EQ_INT(EOS_OK, eos_timing_bucket_init(&bucket, &g_clk, 3u, 1u, 10u));
    eos_timing_fake_advance(&g_fake, 100000u); /* long idle while already full */
    EXPECT_EQ_UINT(3u, eos_timing_bucket_available(&bucket));

    ASSERT_EQ_INT(EOS_OK, eos_timing_bucket_take(&bucket, 3u));
    eos_timing_fake_advance(&g_fake, 100000u); /* long idle while empty */
    EXPECT_EQ_UINT(3u, eos_timing_bucket_available(&bucket));

    /* Idle time spent full buys nothing: after a burst the refill starts from the grid. */
    ASSERT_EQ_INT(EOS_OK, eos_timing_bucket_take(&bucket, 3u));
    eos_timing_fake_advance(&g_fake, 10u);
    EXPECT_EQ_UINT(1u, eos_timing_bucket_available(&bucket));
}

TEST(bucket_refill_product_does_not_overflow)
{
    eos_timing_bucket_t bucket;
    clock_at(0u);
    /* 2^31 periods elapsed times 4 tokens per period = 2^33: more than 32 bits can hold. */
    ASSERT_EQ_INT(EOS_OK, eos_timing_bucket_init(&bucket, &g_clk, UINT32_MAX, 4u, 1u));
    ASSERT_EQ_INT(EOS_OK, eos_timing_bucket_take(&bucket, UINT32_MAX));
    eos_timing_fake_advance(&g_fake, 0x80000000u);
    EXPECT_EQ_UINT(UINT32_MAX, eos_timing_bucket_available(&bucket));

    /* Size 1: the smallest bucket, one action per period. */
    ASSERT_EQ_INT(EOS_OK, eos_timing_bucket_init(&bucket, &g_clk, 1u, UINT32_MAX, 1u));
    EXPECT_EQ_INT(EOS_OK, eos_timing_bucket_take(&bucket, 1u));
    EXPECT_EQ_INT(EOS_ERR_AGAIN, eos_timing_bucket_take(&bucket, 1u));
    eos_timing_fake_advance(&g_fake, 1u);
    EXPECT_EQ_INT(EOS_OK, eos_timing_bucket_take(&bucket, 1u));
}

TEST(bucket_across_wrap)
{
    eos_timing_bucket_t bucket;
    clock_at(UINT32_MAX - 14u);
    ASSERT_EQ_INT(EOS_OK, eos_timing_bucket_init(&bucket, &g_clk, 10u, 1u, 10u));
    ASSERT_EQ_INT(EOS_OK, eos_timing_bucket_take(&bucket, 10u));

    eos_timing_fake_advance(&g_fake, 10u); /* 0xFFFFFFFB: first refill point, before the wrap */
    EXPECT_EQ_UINT(1u, eos_timing_bucket_available(&bucket));
    eos_timing_fake_advance(&g_fake, 9u); /* 0x00000004: wrapped, 1 tick before the second */
    EXPECT_EQ_UINT(4u, eos_timing_now(&g_clk));
    EXPECT_EQ_UINT(1u, eos_timing_bucket_available(&bucket));
    eos_timing_fake_advance(&g_fake, 1u);
    EXPECT_EQ_UINT(2u, eos_timing_bucket_available(&bucket));
    eos_timing_fake_advance(&g_fake, 35u); /* three more refill points, 5 ticks carried */
    EXPECT_EQ_UINT(5u, eos_timing_bucket_available(&bucket));
    eos_timing_fake_advance(&g_fake, 5u);
    EXPECT_EQ_UINT(6u, eos_timing_bucket_available(&bucket));
}

#define TAKE_LOG_MAX 4000u

/*
 * Model with absolute 64-bit time: refill point k is at t0 + k * period, so the number of
 * refills earned by time T is simply (T - t0) / period. No "last refill" bookkeeping, no
 * remainder to carry - a different formulation from the library's incremental one.
 */
TEST(bucket_matches_64bit_model_random)
{
    static uint64_t take_time[TAKE_LOG_MAX];
    static uint32_t take_size[TAKE_LOG_MAX];
    size_t takes = 0u;
    const uint32_t capacity = 20u;
    const uint32_t refill_tokens = 3u;
    const uint32_t period = 7u;
    const uint64_t t0 = UINT64_C(0xFFFFFE00);
    uint64_t now64 = t0;
    uint64_t model_tokens = capacity;
    uint64_t model_refills_done = 0u;
    eos_timing_bucket_t bucket;

    rng_seed(0xB0C4E701u);
    clock_at((eos_timing_tick_t)now64);
    ASSERT_EQ_INT(EOS_OK, eos_timing_bucket_init(&bucket, &g_clk, capacity, refill_tokens, period));

    for (int i = 0; i < 20000; i++) {
        uint64_t advance = rng_below(6u);
        if (rng_below(50u) == 0u) {
            advance = rng_below(400u); /* idle long enough to fill up */
        } else if (rng_below(2000u) == 0u) {
            advance = UINT64_C(0x60000000) + rng_below(100u); /* jump: wraps the 32-bit clock */
        }
        now64 += advance;
        eos_timing_fake_set(&g_fake, (eos_timing_tick_t)now64);

        const uint64_t refills_now = (now64 - t0) / period;
        model_tokens += (refills_now - model_refills_done) * refill_tokens;
        model_tokens = EOS_MIN(model_tokens, (uint64_t)capacity);
        model_refills_done = refills_now;

        if (rng_below(4u) == 0u) {
            ASSERT_EQ_UINT(model_tokens, eos_timing_bucket_available(&bucket));
            continue;
        }
        const uint32_t n = rng_below(6u);
        const eos_status_t expected = (n <= model_tokens) ? EOS_OK : EOS_ERR_AGAIN;
        ASSERT_EQ_INT(expected, eos_timing_bucket_take(&bucket, n));
        if (expected == EOS_OK) {
            model_tokens -= n;
            if ((n != 0u) && (takes < TAKE_LOG_MAX)) {
                take_time[takes] = now64;
                take_size[takes] = n;
                takes++;
            }
        }
    }
    EXPECT_TRUE((now64 >> 32) >= 2u); /* crossed the 32-bit wraparound at least twice */

    /* The rate-limit guarantee stated in the header, checked on what was actually granted: in
     * every window of `window` ticks, tokens taken <= capacity + refill * (window/period + 1). */
    static const uint64_t windows[] = {0u, 1u, 6u, 7u, 50u, 1000u};
    for (size_t w = 0; w < EOS_ARRAY_LEN(windows); w++) {
        const uint64_t limit =
            capacity + ((uint64_t)refill_tokens * ((windows[w] / period) + 1u));
        size_t first = 0u;
        uint64_t in_window = 0u;
        for (size_t last = 0; last < takes; last++) {
            in_window += take_size[last];
            while ((take_time[last] - take_time[first]) > windows[w]) {
                in_window -= take_size[first];
                first++;
            }
            if (in_window > limit) {
                EXPECT_TRUE(in_window <= limit);
                return;
            }
        }
    }
    EXPECT_TRUE(takes > 1000u); /* the property was checked on a meaningful number of grants */
}

int main(void)
{
    RUN_TEST(elapsed_without_and_across_wrap);
    RUN_TEST(deadline_passed_boundaries);
    RUN_TEST(compare_orders_instants);
    RUN_TEST(until_counts_down_to_zero);
    RUN_TEST(tick_helpers_match_64bit_model_random);

    RUN_TEST(clock_init_and_read);
    RUN_TEST(fake_clock_moves_only_on_request);

    RUN_TEST(timeout_argument_errors);
    RUN_TEST(timeout_expires_exactly_at_duration);
    RUN_TEST(timeout_zero_duration_is_expired_at_once);
    RUN_TEST(timeout_restart_counts_from_now);
    RUN_TEST(timeout_across_wrap);
    RUN_TEST(timeout_longest_duration);
    RUN_TEST(timeout_stays_expired_after_counter_comes_round);

    RUN_TEST(timer_argument_errors);
    RUN_TEST(timer_one_shot_fires_once_at_its_deadline);
    RUN_TEST(timer_zero_delay_fires_on_next_process);
    RUN_TEST(timer_maximum_delay_is_accepted_and_ordered);
    RUN_TEST(timers_fire_in_deadline_order_and_ties_in_arming_order);
    RUN_TEST(timer_restart_moves_the_deadline);
    RUN_TEST(timer_stop_prevents_the_callback);
    RUN_TEST(timer_periodic_fires_every_period);
    RUN_TEST(timer_periodic_does_not_drift_when_serviced_late);
    RUN_TEST(timer_periodic_late_call_does_not_burst);
    RUN_TEST(timer_overrun_counter_saturates);
    RUN_TEST(timers_one_shot_and_periodic_across_wrap);
    RUN_TEST(timer_late_call_across_wrap_keeps_phase);
    RUN_TEST(timers_next_reports_time_to_earliest);
    RUN_TEST(timer_callback_may_stop_its_own_periodic_timer);
    RUN_TEST(timer_started_by_a_callback_waits_for_the_next_process_call);
    RUN_TEST(timer_callback_may_stop_a_timer_that_is_due_in_the_same_call);
    RUN_TEST(timer_callback_may_restart_a_timer_that_is_due_in_the_same_call);
    RUN_TEST(timer_nested_process_call_does_nothing);
    RUN_TEST(timers_match_64bit_model_random);

    RUN_TEST(stopwatch_argument_and_state_errors);
    RUN_TEST(stopwatch_tracks_last_min_max_mean);
    RUN_TEST(stopwatch_single_and_zero_length_samples);
    RUN_TEST(stopwatch_restart_and_reset);
    RUN_TEST(stopwatch_across_wrap);
    RUN_TEST(stopwatch_large_samples_use_64bit_sum);
    RUN_TEST(stopwatch_count_saturates_and_mean_freezes);
    RUN_TEST(stopwatch_matches_model_random);

    RUN_TEST(bucket_argument_errors);
    RUN_TEST(bucket_starts_full_and_allows_a_burst);
    RUN_TEST(bucket_take_is_all_or_nothing);
    RUN_TEST(bucket_refills_on_period_boundaries_and_keeps_the_remainder);
    RUN_TEST(bucket_never_exceeds_capacity);
    RUN_TEST(bucket_refill_product_does_not_overflow);
    RUN_TEST(bucket_across_wrap);
    RUN_TEST(bucket_matches_64bit_model_random);
    return UTEST_REPORT();
}

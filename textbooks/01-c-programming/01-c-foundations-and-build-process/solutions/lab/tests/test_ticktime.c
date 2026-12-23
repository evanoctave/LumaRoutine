/* tests/test_ticktime.c - unit tests for the ticktime library. Do not edit.
 *
 * Built and run by tests/run_tests.sh (via "make test"). Uses the repository's single-header
 * test framework, reusable-libraries/c/test-framework/utest.h.
 */
#include <stdint.h>

#include "ticktime.h"
#include "utest.h"

TEST(ms_to_ticks_exact_values)
{
    EXPECT_EQ_UINT(0u, tt_ms_to_ticks(0u, 1000u));
    EXPECT_EQ_UINT(250u, tt_ms_to_ticks(250u, 1000u));
    EXPECT_EQ_UINT(100u, tt_ms_to_ticks(1000u, 100u));
    EXPECT_EQ_UINT(32768u, tt_ms_to_ticks(1000u, 32768u));
}

TEST(ms_to_ticks_rounds_up)
{
    EXPECT_EQ_UINT(1u, tt_ms_to_ticks(1u, 100u));     /* 0.1 tick   -> 1 */
    EXPECT_EQ_UINT(1u, tt_ms_to_ticks(10u, 100u));    /* exactly 1  -> 1 */
    EXPECT_EQ_UINT(2u, tt_ms_to_ticks(11u, 100u));    /* 1.1 ticks  -> 2 */
    EXPECT_EQ_UINT(328u, tt_ms_to_ticks(10u, 32768u)); /* 327.68     -> 328 */
    EXPECT_EQ_UINT(1u, tt_ms_to_ticks(999u, 1u));     /* 0.999 tick -> 1 */
}

TEST(ms_to_ticks_needs_64_bit_intermediate)
{
    /* 3 000 000 * 2000 = 6e9 overflows 32 bits before the division brings it back. */
    EXPECT_EQ_UINT(6000000u, tt_ms_to_ticks(3000000u, 2000u));
    EXPECT_EQ_UINT(UINT32_MAX, tt_ms_to_ticks(UINT32_MAX, 1000u));
}

TEST(ms_to_ticks_saturates_and_rejects_zero_rate)
{
    EXPECT_EQ_UINT(UINT32_MAX, tt_ms_to_ticks(UINT32_MAX, 2000u));
    EXPECT_EQ_UINT(UINT32_MAX, tt_ms_to_ticks(UINT32_MAX, UINT32_MAX));
    EXPECT_EQ_UINT(0u, tt_ms_to_ticks(500u, 0u));
}

TEST(ticks_to_ms_values)
{
    EXPECT_EQ_UINT(0u, tt_ticks_to_ms(0u, 1000u));
    EXPECT_EQ_UINT(10u, tt_ticks_to_ms(1u, 100u));
    EXPECT_EQ_UINT(1000u, tt_ticks_to_ms(32768u, 32768u));
    EXPECT_EQ_UINT(333u, tt_ticks_to_ms(1u, 3u));      /* 333.33 -> 333 (round down) */
    EXPECT_EQ_UINT(999u, tt_ticks_to_ms(32767u, 32768u));
    EXPECT_EQ_UINT(5000000u, tt_ticks_to_ms(5000000u, 1000u)); /* 5e9 intermediate */
}

TEST(ticks_to_ms_saturates_and_rejects_zero_rate)
{
    EXPECT_EQ_UINT(UINT32_MAX, tt_ticks_to_ms(UINT32_MAX, 1u));
    EXPECT_EQ_UINT(UINT32_MAX, tt_ticks_to_ms(4294968u, 1u)); /* 4 294 968 000 > 2^32 - 1 */
    EXPECT_EQ_UINT(4294967000u, tt_ticks_to_ms(4294967u, 1u));
    EXPECT_EQ_UINT(0u, tt_ticks_to_ms(500u, 0u));
}

TEST(expired_without_wrap)
{
    EXPECT_TRUE(tt_expired(100u, 50u, 50u));
    EXPECT_FALSE(tt_expired(100u, 50u, 51u));
    EXPECT_TRUE(tt_expired(100u, 50u, 0u));
    EXPECT_TRUE(tt_expired(50u, 50u, 0u));
    EXPECT_FALSE(tt_expired(50u, 50u, 1u));
}

TEST(expired_across_counter_wrap)
{
    /* start just before the wrap, now just after it: 0x20 = 32 ticks have passed */
    EXPECT_TRUE(tt_expired(0x00000010u, 0xFFFFFFF0u, 32u));
    EXPECT_FALSE(tt_expired(0x00000010u, 0xFFFFFFF0u, 33u));
    /* the deadline start + timeout wraps, but only 8 ticks have passed: not expired */
    EXPECT_FALSE(tt_expired(0xFFFFFFF8u, 0xFFFFFFF0u, 32u));
    /* nothing has passed yet and the deadline wraps */
    EXPECT_FALSE(tt_expired(0xFFFFFFF0u, 0xFFFFFFF0u, 0x20u));
    EXPECT_TRUE(tt_expired(0xFFFFFFEFu, 0xFFFFFFF0u, UINT32_MAX)); /* 2^32 - 1 ticks passed */
}

TEST(split_basic)
{
    struct tt_duration d = tt_split(360000u, 100u); /* exactly one hour */
    EXPECT_EQ_UINT(0u, d.days);
    EXPECT_EQ_UINT(1u, d.hours);
    EXPECT_EQ_UINT(0u, d.minutes);
    EXPECT_EQ_UINT(0u, d.seconds);
    EXPECT_EQ_UINT(0u, d.millis);

    d = tt_split(123456789u, 32768u); /* 3767.602... seconds */
    EXPECT_EQ_UINT(0u, d.days);
    EXPECT_EQ_UINT(1u, d.hours);
    EXPECT_EQ_UINT(2u, d.minutes);
    EXPECT_EQ_UINT(47u, d.seconds);
    EXPECT_EQ_UINT(602u, d.millis);
}

TEST(split_field_limits)
{
    /* one tick short of a day at 1 kHz */
    struct tt_duration d = tt_split(UINT64_C(86399999), 1000u);
    EXPECT_EQ_UINT(0u, d.days);
    EXPECT_EQ_UINT(23u, d.hours);
    EXPECT_EQ_UINT(59u, d.minutes);
    EXPECT_EQ_UINT(59u, d.seconds);
    EXPECT_EQ_UINT(999u, d.millis);

    d = tt_split(UINT64_C(86400000), 1000u);
    EXPECT_EQ_UINT(1u, d.days);
    EXPECT_EQ_UINT(0u, d.hours);
    EXPECT_EQ_UINT(0u, d.minutes);
    EXPECT_EQ_UINT(0u, d.seconds);
    EXPECT_EQ_UINT(0u, d.millis);
}

TEST(split_large_values)
{
    /* 2^32 ticks at 1 kHz: where a 32-bit millisecond counter wraps (about 49.7 days) */
    struct tt_duration d = tt_split(UINT64_C(4294967296), 1000u);
    EXPECT_EQ_UINT(49u, d.days);
    EXPECT_EQ_UINT(17u, d.hours);
    EXPECT_EQ_UINT(2u, d.minutes);
    EXPECT_EQ_UINT(47u, d.seconds);
    EXPECT_EQ_UINT(296u, d.millis);

    /* ticks * 1000 would overflow 64 bits here: the fields must still be right */
    d = tt_split(UINT64_MAX, 1u);
    EXPECT_EQ_UINT(UINT64_C(213503982334601), d.days);
    EXPECT_EQ_UINT(7u, d.hours);
    EXPECT_EQ_UINT(0u, d.minutes);
    EXPECT_EQ_UINT(15u, d.seconds);
    EXPECT_EQ_UINT(0u, d.millis);

    d = tt_split(UINT64_MAX, UINT32_MAX); /* 4294967297 s + 0 ticks */
    EXPECT_EQ_UINT(49710u, d.days);
    EXPECT_EQ_UINT(6u, d.hours);
    EXPECT_EQ_UINT(28u, d.minutes);
    EXPECT_EQ_UINT(17u, d.seconds);
    EXPECT_EQ_UINT(0u, d.millis);
}

TEST(split_zero_rate_gives_all_zero)
{
    struct tt_duration d = tt_split(123456u, 0u);
    EXPECT_EQ_UINT(0u, d.days);
    EXPECT_EQ_UINT(0u, d.hours);
    EXPECT_EQ_UINT(0u, d.minutes);
    EXPECT_EQ_UINT(0u, d.seconds);
    EXPECT_EQ_UINT(0u, d.millis);
}

int main(void)
{
    RUN_TEST(ms_to_ticks_exact_values);
    RUN_TEST(ms_to_ticks_rounds_up);
    RUN_TEST(ms_to_ticks_needs_64_bit_intermediate);
    RUN_TEST(ms_to_ticks_saturates_and_rejects_zero_rate);
    RUN_TEST(ticks_to_ms_values);
    RUN_TEST(ticks_to_ms_saturates_and_rejects_zero_rate);
    RUN_TEST(expired_without_wrap);
    RUN_TEST(expired_across_counter_wrap);
    RUN_TEST(split_basic);
    RUN_TEST(split_field_limits);
    RUN_TEST(split_large_values);
    RUN_TEST(split_zero_rate_gives_all_zero);
    return UTEST_REPORT();
}

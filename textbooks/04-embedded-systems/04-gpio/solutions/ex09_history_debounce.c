/* Solution to exercise 9: bit-history ("shift register") debouncer.
 *
 * Each call shifts the newest raw sample into a 16-bit history word. A press is the pattern
 * "a 0, then HIST_ONES consecutive 1s" in the most recent HIST_ONES + 1 samples. The pattern
 * can match only on the single call where the last 0 is exactly HIST_ONES + 1 samples old,
 * so the function reports each press exactly once with no extra state variable.
 */
#include <stdbool.h>
#include <stdint.h>

#include "utest.h"

#define HIST_ONES    12u                                   /* consecutive closed samples required */
#define HIST_MASK    ((uint16_t)((1u << (HIST_ONES + 1u)) - 1u))   /* the 13 newest samples */
#define HIST_PRESSED ((uint16_t)((1u << HIST_ONES) - 1u))          /* 0 followed by twelve 1s */

/** @return true exactly once per press. Call at a fixed period. *hist starts at 0. */
static bool hist_press_event(uint16_t *hist, bool raw_closed)
{
    *hist = (uint16_t)((uint16_t)(*hist << 1) | (raw_closed ? 1u : 0u));
    return (*hist & HIST_MASK) == HIST_PRESSED;
}

static int feed(uint16_t *hist, const char *samples)
{
    int events = 0;
    for (const char *p = samples; *p != '\0'; p++) {
        if (hist_press_event(hist, *p == '1')) { events++; }
    }
    return events;
}

TEST(fires_on_the_twelfth_consecutive_one)
{
    uint16_t h = 0u;
    EXPECT_EQ_INT(0, feed(&h, "11111111111"));             /* 11 ones */
    EXPECT_TRUE(hist_press_event(&h, true));               /* 12th */
    EXPECT_FALSE(hist_press_event(&h, true));              /* 13th: the 0 has left the window */
}

TEST(fires_once_however_long_the_button_is_held)
{
    uint16_t h = 0u;
    int events = 0;
    for (int i = 0; i < 100000; i++) {
        if (hist_press_event(&h, true)) { events++; }
    }
    EXPECT_EQ_INT(1, events);
}

TEST(bounce_delays_but_does_not_multiply)
{
    uint16_t h = 0u;
    EXPECT_EQ_INT(1, feed(&h, "000" "10110101" "111111111111111111111111" "0100100" "00000000000000000000"));
}

TEST(short_spike_is_ignored)
{
    uint16_t h = 0u;
    EXPECT_EQ_INT(0, feed(&h, "0000" "11111111111" "0000000000000000000000"));   /* 11 ones only */
}

TEST(a_dropout_while_held_causes_a_second_event_documented_weakness)
{
    /* Unlike the integrator, a single 0 restarts the pattern: after 12 more 1s it matches again.
     * Whether that is acceptable is a requirements question; the exercise asks you to notice it. */
    uint16_t h = 0u;
    EXPECT_EQ_INT(2, feed(&h, "111111111111111111" "0" "111111111111111111"));
}

TEST(two_presses_two_events)
{
    uint16_t h = 0u;
    EXPECT_EQ_INT(2, feed(&h, "1111111111111111" "0000000000000000" "1111111111111111" "0000"));
}

int main(void)
{
    RUN_TEST(fires_on_the_twelfth_consecutive_one);
    RUN_TEST(fires_once_however_long_the_button_is_held);
    RUN_TEST(bounce_delays_but_does_not_multiply);
    RUN_TEST(short_spike_is_ignored);
    RUN_TEST(a_dropout_while_held_causes_a_second_event_documented_weakness);
    RUN_TEST(two_presses_two_events);
    return UTEST_REPORT();
}

/* Acceptance tests for lab task B (src/button.c). DO NOT EDIT: make the code pass, not the tests. */
#include "button.h"
#include "utest.h"

static const button_cfg_t k_high_10_10 = { .active_low = false, .press_ms = 10u, .release_ms = 10u };

/* Feed the same level once per millisecond for t in [from, to); count events of each kind. */
static void hold(button_t *b, bool level, uint32_t from, uint32_t to, int *presses, int *releases)
{
    for (uint32_t t = from; t != to; t++) {
        const button_event_t e = button_update(b, level, t);
        if (e == BUTTON_EVENT_PRESSED) { (*presses)++; }
        if (e == BUTTON_EVENT_RELEASED) { (*releases)++; }
    }
}

TEST(b1_starts_released_and_stays_quiet_while_idle)
{
    button_t b;
    int p = 0, r = 0;
    button_init(&b, &k_high_10_10);
    EXPECT_FALSE(button_is_pressed(&b));
    hold(&b, false, 0u, 500u, &p, &r);
    EXPECT_EQ_INT(0, p);
    EXPECT_EQ_INT(0, r);
    EXPECT_FALSE(button_is_pressed(&b));
}

TEST(b1_pin_already_active_at_init_is_still_debounced)
{
    button_t b;
    button_init(&b, &k_high_10_10);
    EXPECT_FALSE(button_is_pressed(&b));
    EXPECT_EQ_INT(BUTTON_EVENT_NONE, button_update(&b, true, 1000u));
    EXPECT_EQ_INT(BUTTON_EVENT_NONE, button_update(&b, true, 1009u));
    EXPECT_EQ_INT(BUTTON_EVENT_PRESSED, button_update(&b, true, 1010u));
}

TEST(b2_press_is_reported_exactly_once_when_the_time_has_elapsed)
{
    button_t b;
    button_init(&b, &k_high_10_10);
    EXPECT_EQ_INT(BUTTON_EVENT_NONE, button_update(&b, false, 0u));
    EXPECT_EQ_INT(BUTTON_EVENT_NONE, button_update(&b, true, 5u));     /* first active sample: t0 = 5 */
    EXPECT_EQ_INT(BUTTON_EVENT_NONE, button_update(&b, true, 10u));
    EXPECT_EQ_INT(BUTTON_EVENT_NONE, button_update(&b, true, 14u));    /* 9 ms: not yet */
    EXPECT_FALSE(button_is_pressed(&b));
    EXPECT_EQ_INT(BUTTON_EVENT_PRESSED, button_update(&b, true, 15u)); /* 10 ms: now */
    EXPECT_TRUE(button_is_pressed(&b));
    EXPECT_EQ_INT(BUTTON_EVENT_NONE, button_update(&b, true, 16u));    /* held: no repeat */
    EXPECT_EQ_INT(BUTTON_EVENT_NONE, button_update(&b, true, 5000u));
    EXPECT_TRUE(button_is_pressed(&b));
}

TEST(b3_bounce_restarts_the_timer)
{
    button_t b;
    button_init(&b, &k_high_10_10);
    EXPECT_EQ_INT(BUTTON_EVENT_NONE, button_update(&b, true, 0u));
    EXPECT_EQ_INT(BUTTON_EVENT_NONE, button_update(&b, true, 8u));
    EXPECT_EQ_INT(BUTTON_EVENT_NONE, button_update(&b, false, 9u));    /* bounce: candidate cancelled */
    EXPECT_EQ_INT(BUTTON_EVENT_NONE, button_update(&b, true, 10u));    /* new candidate, t0 = 10 */
    EXPECT_EQ_INT(BUTTON_EVENT_NONE, button_update(&b, true, 19u));    /* 19 - 0 >= 10, but 19 - 10 < 10 */
    EXPECT_EQ_INT(BUTTON_EVENT_PRESSED, button_update(&b, true, 20u));
}

TEST(b4_release_uses_its_own_time)
{
    const button_cfg_t cfg = { .active_low = false, .press_ms = 5u, .release_ms = 30u };
    button_t b;
    int p = 0, r = 0;
    button_init(&b, &cfg);
    hold(&b, true, 0u, 6u, &p, &r);                                    /* t = 0..5: pressed at t = 5 */
    EXPECT_EQ_INT(1, p);
    EXPECT_EQ_INT(BUTTON_EVENT_NONE, button_update(&b, false, 100u));  /* release candidate, t0 = 100 */
    EXPECT_EQ_INT(BUTTON_EVENT_NONE, button_update(&b, false, 129u));
    EXPECT_TRUE(button_is_pressed(&b));                                /* still pressed until confirmed */
    EXPECT_EQ_INT(BUTTON_EVENT_RELEASED, button_update(&b, false, 130u));
    EXPECT_FALSE(button_is_pressed(&b));
    EXPECT_EQ_INT(BUTTON_EVENT_NONE, button_update(&b, false, 131u));
}

TEST(b4_dropout_while_held_does_not_release)
{
    button_t b;
    int p = 0, r = 0;
    button_init(&b, &k_high_10_10);
    hold(&b, true, 0u, 50u, &p, &r);
    hold(&b, false, 50u, 53u, &p, &r);                                 /* 3 ms dropout */
    hold(&b, true, 53u, 100u, &p, &r);
    EXPECT_EQ_INT(1, p);
    EXPECT_EQ_INT(0, r);
    EXPECT_TRUE(button_is_pressed(&b));
}

TEST(b5_time_not_call_count_decides)
{
    button_t b;
    button_init(&b, &k_high_10_10);
    /* A thousand calls inside the same millisecond prove nothing about duration. */
    for (int i = 0; i < 1000; i++) {
        EXPECT_EQ_INT(BUTTON_EVENT_NONE, button_update(&b, true, 7u));
    }
    /* Two calls 43 ms apart, both active, are enough. */
    EXPECT_EQ_INT(BUTTON_EVENT_PRESSED, button_update(&b, true, 50u));
}

TEST(b6_works_across_the_tick_counter_wraparound)
{
    button_t b;
    button_init(&b, &k_high_10_10);
    EXPECT_EQ_INT(BUTTON_EVENT_NONE, button_update(&b, false, 0xFFFFFFF0u));
    EXPECT_EQ_INT(BUTTON_EVENT_NONE, button_update(&b, true, 0xFFFFFFFAu));   /* t0: 6 ms before wrap */
    EXPECT_EQ_INT(BUTTON_EVENT_NONE, button_update(&b, true, 0xFFFFFFFFu));   /* 5 ms */
    EXPECT_EQ_INT(BUTTON_EVENT_NONE, button_update(&b, true, 0x00000003u));   /* 9 ms */
    EXPECT_EQ_INT(BUTTON_EVENT_PRESSED, button_update(&b, true, 0x00000004u)); /* 10 ms */
    EXPECT_EQ_INT(BUTTON_EVENT_NONE, button_update(&b, false, 0x00000005u));
    EXPECT_EQ_INT(BUTTON_EVENT_RELEASED, button_update(&b, false, 0x0000000Fu));
}

TEST(b7_active_low_wiring)
{
    const button_cfg_t cfg = { .active_low = true, .press_ms = 10u, .release_ms = 10u };
    button_t b;
    int p = 0, r = 0;
    button_init(&b, &cfg);
    hold(&b, true, 0u, 100u, &p, &r);              /* electrical high = idle */
    EXPECT_EQ_INT(0, p);
    EXPECT_FALSE(button_is_pressed(&b));
    hold(&b, false, 100u, 200u, &p, &r);           /* electrical low = pressed */
    EXPECT_EQ_INT(1, p);
    EXPECT_TRUE(button_is_pressed(&b));
    hold(&b, true, 200u, 300u, &p, &r);
    EXPECT_EQ_INT(1, r);
    EXPECT_FALSE(button_is_pressed(&b));
}

TEST(b8_zero_time_means_first_sample_is_believed)
{
    const button_cfg_t cfg = { .active_low = false, .press_ms = 0u, .release_ms = 0u };
    button_t b;
    button_init(&b, &cfg);
    EXPECT_EQ_INT(BUTTON_EVENT_NONE, button_update(&b, false, 0u));
    EXPECT_EQ_INT(BUTTON_EVENT_PRESSED, button_update(&b, true, 1u));
    EXPECT_EQ_INT(BUTTON_EVENT_RELEASED, button_update(&b, false, 2u));
    EXPECT_EQ_INT(BUTTON_EVENT_PRESSED, button_update(&b, true, 3u));
}

TEST(two_buttons_are_independent)
{
    button_t a, b;
    int pa = 0, ra = 0, pb = 0, rb = 0;
    button_init(&a, &k_high_10_10);
    button_init(&b, &k_high_10_10);
    for (uint32_t t = 0u; t < 100u; t++) {
        const button_event_t ea = button_update(&a, true, t);
        const button_event_t eb = button_update(&b, false, t);
        if (ea == BUTTON_EVENT_PRESSED) { pa++; }
        if (ea == BUTTON_EVENT_RELEASED) { ra++; }
        if (eb == BUTTON_EVENT_PRESSED) { pb++; }
        if (eb == BUTTON_EVENT_RELEASED) { rb++; }
    }
    EXPECT_EQ_INT(1, pa);
    EXPECT_EQ_INT(0, ra);
    EXPECT_EQ_INT(0, pb);
    EXPECT_EQ_INT(0, rb);
    EXPECT_TRUE(button_is_pressed(&a));
    EXPECT_FALSE(button_is_pressed(&b));
}

TEST(bouncy_press_and_release_give_one_event_each)
{
    /* 1 ms per character, '1' = active. Bounce at both edges, a spike while idle, a dropout while held. */
    static const char wave[] =
        "0000000000" "11" "000000000000000000"
        "10110101" "1111111111111111111111" "0" "1111111111111111111"
        "0100100" "000000000000000000000000000000000";
    button_t b;
    int p = 0, r = 0;
    button_init(&b, &k_high_10_10);
    for (uint32_t t = 0u; wave[t] != '\0'; t++) {
        const button_event_t e = button_update(&b, wave[t] == '1', t);
        if (e == BUTTON_EVENT_PRESSED) { p++; EXPECT_EQ_UINT(47u, t); }   /* last bounce low at 36; t0 = 37 */
        if (e == BUTTON_EVENT_RELEASED) { r++; EXPECT_EQ_UINT(95u, t); }  /* last bounce high at 84; t0 = 85 */
    }
    EXPECT_EQ_INT(1, p);
    EXPECT_EQ_INT(1, r);
}

int main(void)
{
    RUN_TEST(b1_starts_released_and_stays_quiet_while_idle);
    RUN_TEST(b1_pin_already_active_at_init_is_still_debounced);
    RUN_TEST(b2_press_is_reported_exactly_once_when_the_time_has_elapsed);
    RUN_TEST(b3_bounce_restarts_the_timer);
    RUN_TEST(b4_release_uses_its_own_time);
    RUN_TEST(b4_dropout_while_held_does_not_release);
    RUN_TEST(b5_time_not_call_count_decides);
    RUN_TEST(b6_works_across_the_tick_counter_wraparound);
    RUN_TEST(b7_active_low_wiring);
    RUN_TEST(b8_zero_time_means_first_sample_is_believed);
    RUN_TEST(two_buttons_are_independent);
    RUN_TEST(bouncy_press_and_release_give_one_event_each);
    return UTEST_REPORT();
}

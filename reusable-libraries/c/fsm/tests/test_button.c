/**
 * @file test_button.c
 * @brief Tests of the example machine in examples/button.c, including coverage of every row.
 */
#include "utest.h"

#include "../examples/button.h"

typedef struct {
    unsigned count[3];
    uint32_t last_held;
} reports_t;

static bool row_hit[BUTTON_ROW_COUNT];

static void on_report(void *user, button_report_t report, uint32_t held_ms)
{
    reports_t *r = user;
    r->count[report]++;
    r->last_held = held_ms;
}

static void cover(void *trace_ctx, const eos_fsm_t *fsm, eos_fsm_state_t from,
                  eos_fsm_event_t event, eos_fsm_state_t to, size_t row)
{
    (void)trace_ctx;
    (void)fsm;
    (void)from;
    (void)event;
    (void)to;
    row_hit[row] = true;
}

/* Hold one level for `ms` samples, advancing the clock. */
static void hold(button_t *btn, uint32_t *now, bool down, uint32_t ms)
{
    for (uint32_t i = 0; i < ms; i++) {
        EXPECT_EQ_INT(EOS_OK, button_sample(btn, down, (*now)++));
    }
}

static void setup(button_t *btn, reports_t *r)
{
    *r = (reports_t){0};
    EXPECT_EQ_INT(EOS_OK, button_init(btn, 20u, 500u, on_report, r));
    EXPECT_EQ_INT(EOS_OK, eos_fsm_set_trace(&btn->fsm, cover, NULL));
}

TEST(rejects_bad_arguments)
{
    button_t btn;
    reports_t r;
    EXPECT_EQ_INT(EOS_ERR_ARG, button_init(NULL, 20u, 500u, on_report, &r));
    EXPECT_EQ_INT(EOS_ERR_ARG, button_init(&btn, 20u, 500u, NULL, &r));
    EXPECT_EQ_INT(EOS_ERR_ARG, button_init(&btn, 20u, 20u, on_report, &r));
    EXPECT_EQ_INT(EOS_ERR_ARG, button_sample(NULL, true, 0u));
}

TEST(glitch_is_rejected)
{
    button_t btn;
    reports_t r;
    uint32_t now = 0;
    setup(&btn, &r);
    hold(&btn, &now, true, 19);
    hold(&btn, &now, false, 100);
    EXPECT_EQ_UINT(1, btn.glitches);
    EXPECT_EQ_UINT(0, r.count[BUTTON_SHORT_PRESS]);
    EXPECT_EQ_INT(BTN_IDLE, eos_fsm_state(&btn.fsm));
}

TEST(short_press_with_release_bounce_reports_once)
{
    button_t btn;
    reports_t r;
    uint32_t now = 0;
    setup(&btn, &r);
    hold(&btn, &now, true, 100);
    hold(&btn, &now, false, 3);
    hold(&btn, &now, true, 2);
    hold(&btn, &now, false, 100);
    EXPECT_EQ_UINT(1, r.count[BUTTON_SHORT_PRESS]);
    EXPECT_EQ_UINT(105, r.last_held);
}

TEST(long_press_survives_bounce_and_reports_once)
{
    button_t btn;
    reports_t r;
    uint32_t now = 0;
    setup(&btn, &r);
    hold(&btn, &now, true, 500); /* samples 0..499: one short of the threshold */
    EXPECT_EQ_UINT(0, r.count[BUTTON_LONG_PRESS]);
    hold(&btn, &now, true, 1);
    EXPECT_EQ_UINT(1, r.count[BUTTON_LONG_PRESS]);
    EXPECT_EQ_UINT(500, r.last_held);
    hold(&btn, &now, false, 5);
    hold(&btn, &now, true, 50);
    hold(&btn, &now, false, 100);
    EXPECT_EQ_UINT(1, r.count[BUTTON_LONG_PRESS]);
    EXPECT_EQ_UINT(1, r.count[BUTTON_LONG_RELEASE]);
    EXPECT_EQ_UINT(0, r.count[BUTTON_SHORT_PRESS]);
}

TEST(millisecond_counter_may_wrap)
{
    button_t btn;
    reports_t r;
    uint32_t now = UINT32_MAX - 10u;
    setup(&btn, &r);
    hold(&btn, &now, true, 100);
    hold(&btn, &now, false, 50);
    EXPECT_EQ_UINT(1, r.count[BUTTON_SHORT_PRESS]);
    EXPECT_EQ_UINT(100, r.last_held);
}

TEST(every_transition_row_fired)
{
    for (size_t i = 0; i < BUTTON_ROW_COUNT; i++) {
        EXPECT_TRUE(row_hit[i]);
    }
}

int main(void)
{
    RUN_TEST(rejects_bad_arguments);
    RUN_TEST(glitch_is_rejected);
    RUN_TEST(short_press_with_release_bounce_reports_once);
    RUN_TEST(long_press_survives_bounce_and_reports_once);
    RUN_TEST(millisecond_counter_may_wrap);
    RUN_TEST(every_transition_row_fired); /* must stay last: it checks what the others covered */
    return UTEST_REPORT();
}

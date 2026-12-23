/* Unit tests for the three debouncers in debounce.c (host only). */
#include "bounce_wave.h"
#include "debounce.h"
#include "utest.h"

/* ---- lock-out ------------------------------------------------------------------------- */
TEST(lockout_reacts_to_the_first_edge_immediately)
{
    db_lockout_t d;
    db_lockout_init(&d, false, 10u);
    EXPECT_FALSE(db_lockout_update(&d, false, 0u));
    EXPECT_TRUE(db_lockout_update(&d, true, 5u));          /* zero latency */
}

TEST(lockout_ignores_bounce_inside_the_window)
{
    db_lockout_t d;
    db_lockout_init(&d, false, 10u);
    (void)db_lockout_update(&d, true, 100u);
    EXPECT_TRUE(db_lockout_update(&d, false, 101u));
    EXPECT_TRUE(db_lockout_update(&d, true, 103u));
    EXPECT_TRUE(db_lockout_update(&d, false, 109u));       /* still locked at +9 ms */
    EXPECT_FALSE(db_lockout_update(&d, false, 110u));      /* window over: a real release */
}

TEST(lockout_survives_tick_counter_wraparound)
{
    db_lockout_t d;
    db_lockout_init(&d, false, 10u);
    (void)db_lockout_update(&d, true, 0xFFFFFFFCu);        /* accepted 4 ms before the wrap */
    EXPECT_TRUE(db_lockout_update(&d, false, 0x00000003u)); /* 7 ms later: still locked */
    EXPECT_FALSE(db_lockout_update(&d, false, 0x00000006u)); /* 10 ms later: unlocked */
}

TEST(lockout_is_fooled_by_a_noise_spike)
{
    db_lockout_t d;
    db_lockout_init(&d, false, 10u);
    EXPECT_TRUE(db_lockout_update(&d, true, 0u));          /* a 1 ms spike is taken as a press */
}

/* ---- integrator ----------------------------------------------------------------------- */
TEST(integrator_needs_max_samples_to_flip)
{
    db_integrator_t d;
    db_integrator_init(&d, false, 4u);
    EXPECT_FALSE(db_integrator_update(&d, true));
    EXPECT_FALSE(db_integrator_update(&d, true));
    EXPECT_FALSE(db_integrator_update(&d, true));
    EXPECT_TRUE(db_integrator_update(&d, true));           /* 4th sample reaches the rail */
}

TEST(integrator_has_hysteresis)
{
    db_integrator_t d;
    db_integrator_init(&d, true, 4u);                      /* starts pressed, count = 4 */
    EXPECT_TRUE(db_integrator_update(&d, false));          /* 3 */
    EXPECT_TRUE(db_integrator_update(&d, false));          /* 2 */
    EXPECT_TRUE(db_integrator_update(&d, true));           /* 3: a dropout does not release */
    EXPECT_TRUE(db_integrator_update(&d, false));          /* 2 */
    EXPECT_TRUE(db_integrator_update(&d, false));          /* 1 */
    EXPECT_FALSE(db_integrator_update(&d, false));         /* 0: released */
}

TEST(integrator_saturates_instead_of_wrapping)
{
    db_integrator_t d;
    db_integrator_init(&d, false, 3u);
    for (int i = 0; i < 1000; i++) { (void)db_integrator_update(&d, true); }
    EXPECT_EQ_UINT(3u, d.count);
    for (int i = 0; i < 1000; i++) { (void)db_integrator_update(&d, false); }
    EXPECT_EQ_UINT(0u, d.count);
    EXPECT_FALSE(d.state);
}

/* ---- state machine -------------------------------------------------------------------- */
TEST(fsm_emits_one_press_event_after_n_consecutive_samples)
{
    db_fsm_t d;
    db_fsm_init(&d, 3u);
    EXPECT_EQ_INT(DB_EVENT_NONE, db_fsm_update(&d, true));
    EXPECT_EQ_INT(DB_EVENT_NONE, db_fsm_update(&d, true));
    EXPECT_EQ_INT(DB_EVENT_PRESS, db_fsm_update(&d, true));
    EXPECT_EQ_INT(DB_EVENT_NONE, db_fsm_update(&d, true)); /* held: no repeat */
    EXPECT_TRUE(db_fsm_is_pressed(&d));
}

TEST(fsm_restarts_the_count_on_any_disagreeing_sample)
{
    db_fsm_t d;
    db_fsm_init(&d, 3u);
    (void)db_fsm_update(&d, true);
    (void)db_fsm_update(&d, true);
    EXPECT_EQ_INT(DB_EVENT_NONE, db_fsm_update(&d, false)); /* back to RELEASED */
    EXPECT_EQ_INT(DB_EVENT_NONE, db_fsm_update(&d, true));
    EXPECT_EQ_INT(DB_EVENT_NONE, db_fsm_update(&d, true));
    EXPECT_EQ_INT(DB_EVENT_PRESS, db_fsm_update(&d, true)); /* three in a row at last */
}

TEST(fsm_release_is_symmetric)
{
    db_fsm_t d;
    db_fsm_init(&d, 2u);
    (void)db_fsm_update(&d, true);
    EXPECT_EQ_INT(DB_EVENT_PRESS, db_fsm_update(&d, true));
    EXPECT_EQ_INT(DB_EVENT_NONE, db_fsm_update(&d, false));
    EXPECT_TRUE(db_fsm_is_pressed(&d));                    /* release not confirmed yet */
    EXPECT_EQ_INT(DB_EVENT_RELEASE, db_fsm_update(&d, false));
    EXPECT_FALSE(db_fsm_is_pressed(&d));
}

TEST(fsm_with_confirm_one_follows_the_input)
{
    db_fsm_t d;
    db_fsm_init(&d, 1u);
    EXPECT_EQ_INT(DB_EVENT_PRESS, db_fsm_update(&d, true));
    EXPECT_EQ_INT(DB_EVENT_RELEASE, db_fsm_update(&d, false));
}

/* ---- all three on the shared waveform ------------------------------------------------- */
TEST(shared_waveform_press_counts)
{
    static const char wave[] = BOUNCE_WAVE;
    db_lockout_t lock;
    db_integrator_t integ;
    db_fsm_t fsm;
    db_lockout_init(&lock, false, 10u);
    db_integrator_init(&integ, false, 10u);
    db_fsm_init(&fsm, 10u);
    int n_lock = 0, n_integ = 0, n_fsm = 0, n_release = 0;
    bool p_lock = false, p_integ = false;
    for (int t = 0; t < BOUNCE_WAVE_LEN; t++) {
        const bool raw = (wave[t] == '1');
        const bool a = db_lockout_update(&lock, raw, (uint32_t)t);
        const bool b = db_integrator_update(&integ, raw);
        const db_event_t e = db_fsm_update(&fsm, raw);
        if (a && !p_lock) { n_lock++; }
        if (b && !p_integ) { n_integ++; }
        if (e == DB_EVENT_PRESS) { n_fsm++; }
        if (e == DB_EVENT_RELEASE) { n_release++; }
        p_lock = a;
        p_integ = b;
    }
    EXPECT_EQ_INT(120, BOUNCE_WAVE_LEN);
    EXPECT_TRUE(n_lock > 1);          /* documented weakness: spike and dropout are believed */
    EXPECT_EQ_INT(1, n_integ);
    EXPECT_EQ_INT(1, n_fsm);
    EXPECT_EQ_INT(1, n_release);
}

int main(void)
{
    RUN_TEST(lockout_reacts_to_the_first_edge_immediately);
    RUN_TEST(lockout_ignores_bounce_inside_the_window);
    RUN_TEST(lockout_survives_tick_counter_wraparound);
    RUN_TEST(lockout_is_fooled_by_a_noise_spike);
    RUN_TEST(integrator_needs_max_samples_to_flip);
    RUN_TEST(integrator_has_hysteresis);
    RUN_TEST(integrator_saturates_instead_of_wrapping);
    RUN_TEST(fsm_emits_one_press_event_after_n_consecutive_samples);
    RUN_TEST(fsm_restarts_the_count_on_any_disagreeing_sample);
    RUN_TEST(fsm_release_is_symmetric);
    RUN_TEST(fsm_with_confirm_one_follows_the_input);
    RUN_TEST(shared_waveform_press_counts);
    return UTEST_REPORT();
}

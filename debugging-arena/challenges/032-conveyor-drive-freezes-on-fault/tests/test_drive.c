/* Tests for the drive module. Do not edit: `make test` must pass with this file unchanged.
 *
 * The tests use their own listeners, written against the contract in include/drive.h:
 * a listener is told about an event and reacts through the drive_* functions.
 */
#include "drive.h"
#include "harness.h"

#include <stdatomic.h>
#include <stdlib.h>

/* A simple motor: speed is 3 rpm per permille of duty, current 300 mA + 3 mA per permille. */
static int32_t  plant_rpm(int32_t duty)     { return duty * 3; }
static uint32_t plant_current(int32_t duty) { return 300u + (uint32_t)duty * 3u; }

/* Run `ticks` control ticks on one axis with the simple motor. */
static void run_axis(unsigned axis, unsigned ticks)
{
    for (unsigned t = 0; t < ticks; t++) {
        drive_status_t st;
        CHECK(drive_get_status(axis, &st) == DRIVE_OK);
        CHECK(drive_feedback(axis, plant_rpm(st.duty), plant_current(st.duty)) == DRIVE_OK);
    }
}

/* Run fn(arg) in a second thread and wait for it. If it has not come back after 2 s the
 * test run ends right here with a failure - there is nothing sensible left to test. */
typedef struct {
    void  (*fn)(void *);
    void   *arg;
    gate_t  done;
} bounded_call_t;

static void *bounded_main(void *p)
{
    bounded_call_t *bc = p;
    bc->fn(bc->arg);
    gate_open(&bc->done);
    return NULL;
}

static void call_bounded(void (*fn)(void *), void *arg, const char *what)
{
    static bounded_call_t bc_pool[8];
    static unsigned       bc_used;
    bounded_call_t       *bc = &bc_pool[bc_used++ % 8u];
    pthread_t             th;

    bc->fn = fn;
    bc->arg = arg;
    pthread_mutex_init(&bc->done.mu, NULL);
    pthread_cond_init(&bc->done.cv, NULL);
    bc->done.open = 0;
    if (pthread_create(&th, NULL, bounded_main, bc) != 0) {
        printf("FAIL: cannot create a thread in the test itself\n");
        exit(2);
    }
    if (!gate_wait(&bc->done, 2000)) {
        printf("  FAIL: %s has not returned after 2 s.\n", what);
        printf("\nFAILED: the control thread is stuck\n");
        exit(1);
    }
    pthread_join(th, NULL);
}

/* ---- test 1: the speed loop ----------------------------------------------------------- */
typedef struct {
    unsigned       at_speed[DRIVE_AXES];
    unsigned       overcurrent[DRIVE_AXES];
    drive_status_t last;
} counter_t;

static void counting_listener(void *ctx, unsigned axis, drive_event_t ev, const drive_status_t *st)
{
    counter_t *c = ctx;

    if (axis < DRIVE_AXES) {
        if (ev == DRIVE_EV_AT_SPEED) {
            c->at_speed[axis]++;
        } else if (ev == DRIVE_EV_OVERCURRENT) {
            c->overcurrent[axis]++;
        }
        c->last = *st;
    }
}

static void test_speed_loop(void)
{
    static counter_t cnt;
    drive_status_t   st;

    h_begin("speed loop reaches the target and reports it once");
    memset(&cnt, 0, sizeof cnt);
    drive_init();
    CHECK(drive_add_listener(counting_listener, &cnt) == DRIVE_OK);
    CHECK(drive_add_listener(NULL, NULL) == DRIVE_E_ARG);
    CHECK(drive_set_target(DRIVE_AXES, 100) == DRIVE_E_ARG);
    CHECK(drive_set_target(0u, 3001) == DRIVE_E_ARG);
    CHECK(drive_get_status(0u, NULL) == DRIVE_E_ARG);

    /* A disabled axis keeps duty 0 whatever the target is. */
    CHECK(drive_set_target(0u, 1500) == DRIVE_OK);
    run_axis(0u, 50u);
    CHECK(drive_get_status(0u, &st) == DRIVE_OK);
    CHECK(st.duty == 0 && !st.enabled);
    CHECK(cnt.at_speed[0] == 0u);

    CHECK(drive_enable(0u, true) == DRIVE_OK);
    run_axis(0u, 400u);
    CHECK(drive_get_status(0u, &st) == DRIVE_OK);
    CHECK(st.enabled);
    CHECK(st.target_rpm == 1500);
    CHECK(st.actual_rpm >= 1470 && st.actual_rpm <= 1530);
    CHECK(st.duty >= 0 && st.duty <= DRIVE_DUTY_MAX);
    CHECK(cnt.at_speed[0] == 1u);                 /* once, not on every tick */
    CHECK(cnt.last.target_rpm == 1500);
    CHECK(cnt.overcurrent[0] == 0u);

    /* A new target is reported again when it is reached. */
    CHECK(drive_set_target(0u, 600) == DRIVE_OK);
    run_axis(0u, 400u);
    CHECK(cnt.at_speed[0] == 2u);
    CHECK(drive_get_status(0u, &st) == DRIVE_OK);
    CHECK(st.actual_rpm >= 588 && st.actual_rpm <= 612);
    h_end();
}

/* ---- test 2: a listener that switches the axis off on over-current --------------------- */
typedef struct {
    unsigned trips;
    uint32_t seen_current;
    int      enable_rc;
} interlock_t;

static void interlock_listener(void *ctx, unsigned axis, drive_event_t ev, const drive_status_t *st)
{
    interlock_t *il = ctx;

    if (ev == DRIVE_EV_OVERCURRENT) {
        il->trips++;
        il->seen_current = st->current_ma;
        il->enable_rc = drive_enable(axis, false);
    }
}

static void overcurrent_ticks(void *arg)
{
    const unsigned axis = *(const unsigned *)arg;

    for (unsigned t = 0; t < DRIVE_OVERCURRENT_SAMPLES + 2u; t++) {
        (void)drive_feedback(axis, 0, DRIVE_CURRENT_LIMIT_MA + 700u);
    }
}

static void test_listener_switches_axis_off(void)
{
    static interlock_t il;
    static unsigned    axis = 1u;
    drive_status_t     st;

    h_begin("a listener switches the axis off when it is told about an over-current");
    memset(&il, 0, sizeof il);
    il.enable_rc = 99;
    drive_init();
    CHECK(drive_add_listener(interlock_listener, &il) == DRIVE_OK);
    CHECK(drive_set_target(axis, 900) == DRIVE_OK);
    CHECK(drive_enable(axis, true) == DRIVE_OK);
    run_axis(axis, 300u);

    /* Two samples above the limit are not a fault yet. */
    CHECK(drive_feedback(axis, 900, DRIVE_CURRENT_LIMIT_MA + 1u) == DRIVE_OK);
    CHECK(drive_feedback(axis, 900, DRIVE_CURRENT_LIMIT_MA + 1u) == DRIVE_OK);
    CHECK(drive_feedback(axis, 900, DRIVE_CURRENT_LIMIT_MA) == DRIVE_OK);
    CHECK(il.trips == 0u);

    call_bounded(overcurrent_ticks, &axis, "drive_feedback() with a persistent over-current");

    CHECK(il.trips == 1u);
    CHECK(il.seen_current == DRIVE_CURRENT_LIMIT_MA + 700u);
    CHECK(il.enable_rc == DRIVE_OK);
    CHECK(drive_get_status(axis, &st) == DRIVE_OK);
    CHECK(!st.enabled);
    CHECK(st.duty == 0);
    CHECK(st.faults == 1u);

    /* Switching the axis on again clears the fault; a second jam trips again. */
    CHECK(drive_enable(axis, true) == DRIVE_OK);
    run_axis(axis, 300u);
    CHECK(drive_get_status(axis, &st) == DRIVE_OK);
    CHECK(st.enabled && st.duty > 0);
    call_bounded(overcurrent_ticks, &axis, "drive_feedback() with a second over-current");
    CHECK(il.trips == 2u);
    CHECK(drive_get_status(axis, &st) == DRIVE_OK);
    CHECK(!st.enabled && st.duty == 0 && st.faults == 2u);
    h_end();
}

/* ---- test 3: a listener that reads and re-targets other axes --------------------------- */
typedef struct {
    unsigned calls;
    int      rc_sum;
    int32_t  seen_target_of_axis2;
} follower_t;

static void follower_listener(void *ctx, unsigned axis, drive_event_t ev, const drive_status_t *st)
{
    follower_t *f = ctx;

    /* When belt 0 is up to speed, start belt 2 at the same speed. */
    if (ev == DRIVE_EV_AT_SPEED && axis == 0u) {
        drive_status_t other;
        f->calls++;
        f->rc_sum += drive_get_status(2u, &other);
        f->seen_target_of_axis2 = other.target_rpm;
        f->rc_sum += drive_set_target(2u, st->target_rpm);
        f->rc_sum += drive_enable(2u, true);
    }
}

static void follow_ticks(void *arg)
{
    (void)arg;
    run_axis(0u, 400u);
}

static void test_listener_uses_other_axes(void)
{
    static follower_t fo;
    drive_status_t    st;

    h_begin("a listener starts another belt when the first one is at speed");
    memset(&fo, 0, sizeof fo);
    drive_init();
    CHECK(drive_add_listener(follower_listener, &fo) == DRIVE_OK);
    CHECK(drive_set_target(2u, 123) == DRIVE_OK);
    CHECK(drive_set_target(0u, 1800) == DRIVE_OK);
    CHECK(drive_enable(0u, true) == DRIVE_OK);

    call_bounded(follow_ticks, NULL, "drive_feedback() on the tick that reaches the target");

    CHECK(fo.calls == 1u);
    CHECK(fo.rc_sum == 0);
    CHECK(fo.seen_target_of_axis2 == 123);
    CHECK(drive_get_status(2u, &st) == DRIVE_OK);
    CHECK(st.enabled && st.target_rpm == 1800);
    run_axis(2u, 400u);
    CHECK(drive_get_status(2u, &st) == DRIVE_OK);
    CHECK(st.actual_rpm >= 1764 && st.actual_rpm <= 1836);
    h_end();
}

/* ---- test 4: control ticks, an operator and listeners at the same time ------------------ */
enum { MT_ROUNDS = 300 };

typedef struct {
    atomic_uint at_speed;
    atomic_uint trips;
    atomic_uint bad;
} mt_shared_t;

static mt_shared_t g_mt;

static void mt_listener(void *ctx, unsigned axis, drive_event_t ev, const drive_status_t *st)
{
    mt_shared_t   *s = ctx;
    drive_status_t now;

    if (st->duty < 0 || st->duty > DRIVE_DUTY_MAX || axis >= DRIVE_AXES) {
        atomic_fetch_add(&s->bad, 1u);
    }
    if (drive_get_status(axis, &now) != DRIVE_OK) {
        atomic_fetch_add(&s->bad, 1u);
    }
    if (ev == DRIVE_EV_OVERCURRENT) {
        atomic_fetch_add(&s->trips, 1u);
        (void)drive_enable(axis, false);
    } else {
        atomic_fetch_add(&s->at_speed, 1u);
    }
}

/* One belt: run up, jam, get switched off by the listener, be switched on again; repeat. */
static void *mt_belt_main(void *arg)
{
    const unsigned axis = *(const unsigned *)arg;

    for (int round = 0; round < MT_ROUNDS; round++) {
        drive_status_t st;
        (void)drive_set_target(axis, 600 + 300 * (int32_t)axis);
        (void)drive_enable(axis, true);
        run_axis(axis, 150u);
        for (unsigned t = 0; t < DRIVE_OVERCURRENT_SAMPLES; t++) {
            (void)drive_feedback(axis, 0, DRIVE_CURRENT_LIMIT_MA + 100u);
        }
        (void)drive_get_status(axis, &st);
        if (st.enabled || st.duty != 0) {
            atomic_fetch_add(&g_mt.bad, 1u);
        }
    }
    return NULL;
}

static void *mt_panel_main(void *arg)
{
    atomic_bool *stop = arg;

    while (!atomic_load(stop)) {
        for (unsigned axis = 0; axis < DRIVE_AXES; axis++) {
            drive_status_t st;
            if (drive_get_status(axis, &st) != DRIVE_OK || st.duty < 0 || st.duty > DRIVE_DUTY_MAX) {
                atomic_fetch_add(&g_mt.bad, 1u);
            }
        }
    }
    return NULL;
}

static void test_threads_together(void)
{
    static unsigned    axes[DRIVE_AXES] = { 0u, 1u, 2u };
    static atomic_bool stop;
    pthread_t          belts[DRIVE_AXES], panel;
    drive_status_t     st;

    h_begin("three control threads, a status reader and a reacting listener");
    drive_init();
    CHECK(drive_add_listener(mt_listener, &g_mt) == DRIVE_OK);
    atomic_store(&stop, false);
    if (pthread_create(&panel, NULL, mt_panel_main, &stop) != 0) {
        printf("FAIL: cannot create a thread in the test itself\n");
        exit(2);
    }
    for (unsigned i = 0; i < DRIVE_AXES; i++) {
        if (pthread_create(&belts[i], NULL, mt_belt_main, &axes[i]) != 0) {
            printf("FAIL: cannot create a thread in the test itself\n");
            exit(2);
        }
    }
    for (unsigned i = 0; i < DRIVE_AXES; i++) {
        pthread_join(belts[i], NULL);
    }
    atomic_store(&stop, true);
    pthread_join(panel, NULL);

    CHECK(atomic_load(&g_mt.bad) == 0u);
    CHECK(atomic_load(&g_mt.trips) == DRIVE_AXES * MT_ROUNDS);
    CHECK(atomic_load(&g_mt.at_speed) == DRIVE_AXES * MT_ROUNDS);
    for (unsigned axis = 0; axis < DRIVE_AXES; axis++) {
        CHECK(drive_get_status(axis, &st) == DRIVE_OK);
        CHECK(st.faults == MT_ROUNDS);
        CHECK(!st.enabled);
    }
    h_end();
}

int main(void)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    h_watchdog(10);

    test_speed_loop();
    test_listener_switches_axis_off();
    test_listener_uses_other_axes();
    test_threads_together();

    return h_finish();
}

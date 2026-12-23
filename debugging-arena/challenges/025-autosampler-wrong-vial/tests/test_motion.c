/* Target tests for the motion module (run under QEMU). Do not edit: `make test` must pass with
 * this file as it is. Only motion.h, soft_timer.h and the HAL are used. */
#include <stddef.h>
#include <stdint.h>

#include "motion.h"
#include "soft_timer.h"
#include "uart_console.h"

static unsigned g_checks_failed;
static uint32_t g_arrival_case;

static void fail(const char *what, int line)
{
    if (g_checks_failed < 8u) {
        console_puts("    FAIL line ");
        console_put_u32((uint32_t)line);
        console_puts(" (arrival tick ");
        console_put_u32(g_arrival_case);
        console_puts("): ");
        console_puts(what);
        console_puts("\n");
    }
    g_checks_failed++;
}
#define CHECK(c) do { if (!(c)) { fail(#c, __LINE__); } } while (0)

/* ---- mechanics: an axis jumps to its destination at a chosen tick ---------------------- */
static int32_t g_pos[AXIS_COUNT];
static int32_t g_dest[AXIS_COUNT];
static uint32_t g_arrive_at[AXIS_COUNT];

int32_t hal_encoder_read(unsigned axis)
{
    CHECK(axis < AXIS_COUNT);
    return axis < AXIS_COUNT ? g_pos[axis] : 0;
}

void hal_motor_set(unsigned axis, int direction)
{
    (void)direction;
    CHECK(axis < AXIS_COUNT);           /* no commands to motors that do not exist */
}

static void send_axis(unsigned axis, int32_t dest, uint32_t ticks_from_now)
{
    g_dest[axis] = dest;
    g_arrive_at[axis] = timer_now() + ticks_from_now;
}

static void run(uint32_t ticks)
{
    for (uint32_t i = 0; i < ticks; i++) {
        for (unsigned a = 0; a < AXIS_COUNT; a++) {
            if (timer_now() >= g_arrive_at[a]) {
                g_pos[a] = g_dest[a];
            }
        }
        motion_poll();
        timer_tick();
    }
}

static void reset(void)
{
    timer_init();
    motion_init();
    for (unsigned a = 0; a < AXIS_COUNT; a++) {
        g_pos[a] = 0;
        g_dest[a] = 0;
        g_arrive_at[a] = 0;
    }
}

/* ---- one record per requested move ------------------------------------------------------ */
typedef struct order {
    unsigned axis;
    int32_t target;
    unsigned reports;
    move_status_t status;
    struct order *then;                 /* started from this order's callback */
    uint32_t then_takes;
} order_t;

static void start(order_t *o, uint32_t takes);

static void done(void *ctx, unsigned axis, move_status_t status)
{
    order_t *o = ctx;
    CHECK(o != NULL);
    if (o == NULL) {
        return;
    }
    o->reports++;
    o->status = status;
    CHECK(axis == o->axis);
    if (status == MOVE_OK) {            /* "OK" must mean: the axis is there */
        CHECK(g_pos[o->axis] == o->target);
    }
    if (o->then != NULL && o->reports == 1) {
        start(o->then, o->then_takes);
    }
}

static void start(order_t *o, uint32_t takes)
{
    send_axis(o->axis, o->target, takes);
    CHECK(motion_start(o->axis, o->target, done, o));
}

static void all_idle(void)
{
    CHECK(motion_records_in_use() == 0);
    CHECK(timer_running() == 0);
    CHECK(!motion_busy(AXIS_CAROUSEL));
    CHECK(!motion_busy(AXIS_PROBE));
}

/* ---- tests ------------------------------------------------------------------------------ */
static void test_normal_move(void)
{
    reset();
    order_t a = {.axis = AXIS_CAROUSEL, .target = 1000};
    start(&a, 100);
    CHECK(!motion_start(AXIS_CAROUSEL, 5, done, &a));   /* busy */
    run(100 + MOTION_SETTLE_TICKS - 5);
    CHECK(a.reports == 0);
    run(20);
    CHECK(a.reports == 1 && a.status == MOVE_OK);
    all_idle();
}

static void test_axis_that_never_arrives(void)
{
    reset();
    order_t a = {.axis = AXIS_PROBE, .target = 300};
    start(&a, 100000);
    run(MOTION_DEADLINE_TICKS - 5);
    CHECK(a.reports == 0);
    run(20);
    CHECK(a.reports == 1 && a.status == MOVE_TIMEOUT);
    all_idle();
}

static void test_leaving_the_window_restarts_settling(void)
{
    reset();
    order_t a = {.axis = AXIS_CAROUSEL, .target = 800};
    start(&a, 50);
    run(50 + MOTION_SETTLE_TICKS / 2);
    g_pos[AXIS_CAROUSEL] = 700;                     /* knocked out of position ... */
    g_dest[AXIS_CAROUSEL] = 700;
    run(MOTION_SETTLE_TICKS);
    CHECK(a.reports == 0);
    send_axis(AXIS_CAROUSEL, 800, 10);              /* ... and back */
    run(10 + MOTION_SETTLE_TICKS + 5);
    CHECK(a.reports == 1 && a.status == MOVE_OK);
    all_idle();
}

enum follow_up { NOTHING, SAME_AXIS, OTHER_AXIS };

/* A move that arrives around the last possible moment, for every arrival tick nearby. */
static void late_arrivals(enum follow_up what)
{
    const uint32_t middle = MOTION_DEADLINE_TICKS - MOTION_SETTLE_TICKS;
    for (uint32_t t = middle - 5u; t <= middle + 5u; t++) {
        g_arrival_case = t;
        reset();
        order_t next = {.axis = what == OTHER_AXIS ? AXIS_PROBE : AXIS_CAROUSEL, .target = 2000};
        order_t first = {.axis = AXIS_CAROUSEL, .target = 1000, .then_takes = 100};
        first.then = what == NOTHING ? NULL : &next;
        start(&first, t);
        run(2u * MOTION_DEADLINE_TICKS);

        CHECK(first.reports == 1);
        if (what != NOTHING) {
            CHECK(next.reports == 1);
            CHECK(next.status == MOVE_OK);          /* it had all the time in the world */
        }
        all_idle();
    }
    g_arrival_case = 0;
}

static void test_late_arrival(void)                       { late_arrivals(NOTHING); }
static void test_late_arrival_then_same_axis(void)        { late_arrivals(SAME_AXIS); }
static void test_late_arrival_then_other_axis(void)       { late_arrivals(OTHER_AXIS); }

#define RUN(t) do {                                                              \
        unsigned before = g_checks_failed;                                       \
        console_puts("[ RUN ] " #t "\n");                                        \
        t();                                                                     \
        console_puts(g_checks_failed == before ? "[  OK ] " : "[FAIL ] ");       \
        console_puts(#t "\n");                                                   \
    } while (0)

int main(void)
{
    console_init();
    RUN(test_normal_move);
    RUN(test_axis_that_never_arrives);
    RUN(test_leaving_the_window_restarts_settling);
    /* the follow-up cases first: the case without one can take the firmware down with it */
    RUN(test_late_arrival_then_same_axis);
    RUN(test_late_arrival_then_other_axis);
    RUN(test_late_arrival);

    console_puts(g_checks_failed == 0 ? "all tests passed\n" : "TESTS FAILED\n");
    return g_checks_failed == 0 ? 0 : 1;
}

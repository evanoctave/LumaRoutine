#include "motion.h"

#include <stddef.h>

#include "block_pool.h"
#include "soft_timer.h"

typedef struct move {
    int32_t target;
    move_done_fn done;
    void *ctx;
    timer_id_t deadline;
    timer_id_t settle;          /* TIMER_NONE while outside the window */
    unsigned axis;
} move_t;

static move_t g_records[AXIS_COUNT];
static block_pool_t g_pool;
static move_t *g_active[AXIS_COUNT];

void motion_init(void)
{
    pool_init(&g_pool, g_records, sizeof g_records[0], AXIS_COUNT);
    for (unsigned a = 0; a < AXIS_COUNT; a++) {
        g_active[a] = NULL;
    }
}

/* Single exit for every move: stop the motor and the timers, give the record back, and only
 * then tell the owner, so that the owner can start the next move from the callback. */
static void finish(move_t *mv, move_status_t status)
{
    const unsigned axis = mv->axis;
    const move_done_fn done = mv->done;
    void *const ctx = mv->ctx;

    hal_motor_set(axis, 0);
    timer_stop(mv->deadline);
    timer_stop(mv->settle);
    g_active[axis] = NULL;
    pool_free(&g_pool, mv);

    done(ctx, axis, status);
}

static void on_deadline(void *arg)
{
    finish(arg, MOVE_TIMEOUT);
}

static void on_settled(void *arg)
{
    finish(arg, MOVE_OK);
}

bool motion_start(unsigned axis, int32_t target, move_done_fn done, void *ctx)
{
    if (axis >= AXIS_COUNT || done == NULL || g_active[axis] != NULL) {
        return false;
    }
    move_t *mv = pool_alloc(&g_pool);
    if (mv == NULL) {
        return false;
    }
    mv->axis = axis;
    mv->target = target;
    mv->done = done;
    mv->ctx = ctx;
    mv->settle = TIMER_NONE;
    mv->deadline = timer_start(MOTION_DEADLINE_TICKS, on_deadline, mv);
    if (mv->deadline == TIMER_NONE) {
        pool_free(&g_pool, mv);
        return false;
    }
    g_active[axis] = mv;
    return true;
}

static void poll_axis(move_t *mv)
{
    const int32_t error = mv->target - hal_encoder_read(mv->axis);

    if (error >= -MOTION_WINDOW && error <= MOTION_WINDOW) {
        hal_motor_set(mv->axis, 0);
        if (mv->settle == TIMER_NONE) {
            mv->settle = timer_start(MOTION_SETTLE_TICKS, on_settled, mv);
        }
    } else {
        /* overshoot or not there yet: any settling so far does not count */
        timer_stop(mv->settle);
        mv->settle = TIMER_NONE;
        hal_motor_set(mv->axis, error > 0 ? 1 : -1);
    }
}

void motion_poll(void)
{
    for (unsigned a = 0; a < AXIS_COUNT; a++) {
        if (g_active[a] != NULL) {
            poll_axis(g_active[a]);
        }
    }
}

bool motion_busy(unsigned axis)
{
    return axis < AXIS_COUNT && g_active[axis] != NULL;
}

unsigned motion_records_in_use(void)
{
    return pool_used(&g_pool);
}

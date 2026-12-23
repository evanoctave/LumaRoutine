/**
 * @file timing_timer.c
 * @brief Software timers: a caller-owned, deadline-sorted, intrusive singly linked list.
 *
 * "Intrusive" means the list link (`next`) lives inside the caller's timer object, so the set
 * needs no storage of its own and no allocation. The list is kept sorted so that the common case
 * of process() - nothing is due - is one comparison against the head.
 */
#include "eos/timing.h"

/*
 * Insert `timer` into the armed list, after every timer whose deadline is earlier or equal.
 * Going after the equal ones makes timers with the same deadline fire in arming order.
 *
 * `link` always points at the pointer that would have to change to insert at the current
 * position: first the list head, then some timer's `next` field. That removes the special case
 * "insert before the first element" that a `prev` pointer would need.
 */
static void insert_sorted(eos_timing_timers_t *timers, eos_timing_timer_t *timer)
{
    eos_timing_timer_t **link = &timers->armed;
    while ((*link != NULL) && (eos_timing_compare((*link)->deadline, timer->deadline) <= 0)) {
        link = &(*link)->next;
    }
    timer->next = *link;
    *link = timer;
    timer->owner = timers;
}

/* Remove `timer` from the list that starts at `*link`. Returns false when it is not in it. */
static bool unlink_from(eos_timing_timer_t **link, const eos_timing_timer_t *timer)
{
    while (*link != NULL) {
        if (*link == timer) {
            *link = timer->next;
            return true;
        }
        link = &(*link)->next;
    }
    return false;
}

/*
 * Take an active timer out of its set. During process() a timer is in one of two lists: `armed`,
 * or `due` when it has expired and its callback has not run yet. A callback may stop or restart
 * such a timer, so both lists are searched.
 */
static void disarm(eos_timing_timers_t *timers, eos_timing_timer_t *timer)
{
    if (!unlink_from(&timers->armed, timer)) {
        (void)unlink_from(&timers->due, timer);
    }
    timer->next = NULL;
    timer->owner = NULL;
}

/* Common part of start_once and start_periodic. `delay` is the time to the first expiry. */
static eos_status_t arm(eos_timing_timers_t *timers, eos_timing_timer_t *timer,
                        eos_timing_tick_t delay, eos_timing_tick_t period)
{
    if ((timers == NULL) || (timers->clk == NULL) || (timer == NULL) || (timer->fn == NULL)) {
        return EOS_ERR_ARG;
    }
    if (delay > EOS_TIMING_TIMER_MAX_DELAY) {
        return EOS_ERR_RANGE;
    }
    if ((timer->owner != NULL) && (timer->owner != timers)) {
        return EOS_ERR_STATE;
    }
    if (timer->owner == timers) {
        disarm(timers, timer); /* restart: remove, then insert at the new position */
    }
    timer->deadline = (eos_timing_tick_t)(eos_timing_now(timers->clk) + delay);
    timer->period = period;
    timer->overruns = 0u;
    insert_sorted(timers, timer);
    return EOS_OK;
}

eos_status_t eos_timing_timers_init(eos_timing_timers_t *timers, const eos_timing_clock_t *clk)
{
    if ((timers == NULL) || (clk == NULL) || (clk->now == NULL)) {
        return EOS_ERR_ARG;
    }
    timers->clk = clk;
    timers->armed = NULL;
    timers->due = NULL;
    timers->processing = false;
    return EOS_OK;
}

eos_status_t eos_timing_timer_init(eos_timing_timer_t *timer, eos_timing_timer_fn fn, void *ctx)
{
    if ((timer == NULL) || (fn == NULL)) {
        return EOS_ERR_ARG;
    }
    timer->next = NULL;
    timer->owner = NULL;
    timer->fn = fn;
    timer->ctx = ctx;
    timer->deadline = 0u;
    timer->period = 0u;
    timer->overruns = 0u;
    return EOS_OK;
}

eos_status_t eos_timing_timer_start_once(eos_timing_timers_t *timers, eos_timing_timer_t *timer,
                                         eos_timing_tick_t delay)
{
    return arm(timers, timer, delay, 0u);
}

eos_status_t eos_timing_timer_start_periodic(eos_timing_timers_t *timers, eos_timing_timer_t *timer,
                                             eos_timing_tick_t period)
{
    if (period == 0u) {
        return EOS_ERR_RANGE; /* a period of 0 would mean "fire continuously" */
    }
    return arm(timers, timer, period, period);
}

eos_status_t eos_timing_timer_stop(eos_timing_timers_t *timers, eos_timing_timer_t *timer)
{
    if ((timers == NULL) || (timer == NULL)) {
        return EOS_ERR_ARG;
    }
    if (timer->owner == NULL) {
        return EOS_OK; /* already idle */
    }
    if (timer->owner != timers) {
        return EOS_ERR_STATE;
    }
    disarm(timers, timer);
    return EOS_OK;
}

bool eos_timing_timer_is_active(const eos_timing_timer_t *timer)
{
    return (timer != NULL) && (timer->owner != NULL);
}

uint32_t eos_timing_timer_overruns(const eos_timing_timer_t *timer)
{
    return (timer != NULL) ? timer->overruns : 0u;
}

/*
 * Move every timer that is due at `now` from `armed` to `due`. Because `armed` is sorted, the due
 * timers are a prefix of it: find the last due one and cut the list after it.
 */
static void detach_due(eos_timing_timers_t *timers, eos_timing_tick_t now)
{
    eos_timing_timer_t *last_due = NULL;
    for (eos_timing_timer_t *t = timers->armed;
         (t != NULL) && eos_timing_deadline_passed(now, t->deadline); t = t->next) {
        last_due = t;
    }
    if (last_due == NULL) {
        return;
    }
    timers->due = timers->armed;
    timers->armed = last_due->next;
    last_due->next = NULL;
}

/*
 * Give a periodic timer that expired at `timer->deadline` its next deadline and put it back.
 *
 * The new deadline is the old one plus a whole number of periods - never `now + period` - so the
 * schedule keeps its phase and does not drift. When processing is less than one period late (the
 * normal case) that number is 1 and no division is needed. Otherwise the periods that were missed
 * entirely are skipped and counted instead of being fired in a burst.
 */
static void rearm_periodic(eos_timing_timers_t *timers, eos_timing_timer_t *timer,
                           eos_timing_tick_t now)
{
    const eos_timing_tick_t late = eos_timing_elapsed(now, timer->deadline);
    eos_timing_tick_t periods = 1u;
    if (late >= timer->period) {
        const eos_timing_tick_t skipped = late / timer->period;
        const uint32_t room = UINT32_MAX - timer->overruns;
        timer->overruns += (skipped < room) ? skipped : room; /* saturate, do not wrap */
        periods = skipped + 1u;
    }
    /* old deadline + periods*period > old deadline + late == now: strictly in the future. */
    timer->deadline = (eos_timing_tick_t)(timer->deadline + (periods * timer->period));
    insert_sorted(timers, timer);
}

size_t eos_timing_timers_process(eos_timing_timers_t *timers)
{
    if ((timers == NULL) || (timers->clk == NULL) || timers->processing) {
        return 0u;
    }
    timers->processing = true;

    /* One clock read for the whole call: every decision below uses the same instant, and timers
     * armed by callbacks (deadline >= this instant, in a different list) cannot be picked up
     * again. That is what bounds the work of a single call. */
    const eos_timing_tick_t now = eos_timing_now(timers->clk);
    detach_due(timers, now);

    size_t fired = 0u;
    while (timers->due != NULL) {
        eos_timing_timer_t *timer = timers->due;
        timers->due = timer->next;
        timer->next = NULL;

        /* Update the timer's state BEFORE calling out, so the callback sees a consistent timer
         * and is free to stop or restart it. */
        if (timer->period != 0u) {
            rearm_periodic(timers, timer, now);
        } else {
            timer->owner = NULL;
        }
        fired++;
        timer->fn(timer, timer->ctx);
    }

    timers->processing = false;
    return fired;
}

eos_status_t eos_timing_timers_next(const eos_timing_timers_t *timers,
                                    eos_timing_tick_t *ticks_until)
{
    if ((timers == NULL) || (timers->clk == NULL) || (ticks_until == NULL)) {
        return EOS_ERR_ARG;
    }
    if (timers->armed == NULL) {
        return EOS_ERR_EMPTY;
    }
    *ticks_until = eos_timing_until(eos_timing_now(timers->clk), timers->armed->deadline);
    return EOS_OK;
}

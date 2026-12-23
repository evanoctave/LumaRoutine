#include "tpool.h"

/* Handle = generation (high bits) and slot index + 1 (low byte), so that 0 is never valid. */
static tp_handle_t make_handle(uint32_t gen, unsigned i)
{
    return (gen << 8) | (i + 1u);
}

/* "a is at or before b" for points less than 2^31 apart. */
static bool at_or_before(uint32_t a, uint32_t b)
{
    return (uint32_t)(b - a) < 0x80000000u;
}

void tp_init(tpool_t *tp, tp_clock_fn clock, void *clock_ctx)
{
    tpool_t zero = {0};
    *tp = zero;
    tp->clock = clock;
    tp->clock_ctx = clock_ctx;
}

tp_handle_t tp_start(tpool_t *tp, uint32_t delay, uint32_t period, tp_callback_fn fn, void *arg)
{
    if (fn == 0 || delay >= 0x80000000u || period >= 0x80000000u) {
        return TP_INVALID;
    }
    for (unsigned i = 0; i < TP_CAPACITY; i++) {
        if (!tp->slot[i].used) {
            tp->slot[i].used = true;
            tp->slot[i].deadline = tp->clock(tp->clock_ctx) + delay;
            tp->slot[i].period = period;
            tp->slot[i].generation = (tp->slot[i].generation + 1u) & 0xFFFFFFu;
            tp->slot[i].order = tp->next_order++;
            tp->slot[i].fn = fn;
            tp->slot[i].arg = arg;
            return make_handle(tp->slot[i].generation, i);
        }
    }
    return TP_INVALID;
}

bool tp_cancel(tpool_t *tp, tp_handle_t h)
{
    unsigned i = (h & 0xFFu) - 1u;               /* h == 0 wraps to a huge index */
    if (i >= TP_CAPACITY || !tp->slot[i].used || make_handle(tp->slot[i].generation, i) != h) {
        return false;
    }
    tp->slot[i].used = false;
    return true;
}

unsigned tp_poll(tpool_t *tp)
{
    const uint32_t now = tp->clock(tp->clock_ctx);
    const uint64_t barrier = tp->next_order;     /* anything started later must wait */
    unsigned ran = 0u;

    for (;;) {
        unsigned best = TP_CAPACITY;
        for (unsigned i = 0; i < TP_CAPACITY; i++) {
            if (!tp->slot[i].used || tp->slot[i].order >= barrier
                || !at_or_before(tp->slot[i].deadline, now)) {
                continue;
            }
            /* Larger lateness = earlier deadline. */
            if (best == TP_CAPACITY
                || now - tp->slot[i].deadline > now - tp->slot[best].deadline
                || (tp->slot[i].deadline == tp->slot[best].deadline
                    && tp->slot[i].order < tp->slot[best].order)) {
                best = i;
            }
        }
        if (best == TP_CAPACITY) {
            return ran;
        }
        uint32_t missed = 0u;
        const tp_callback_fn fn = tp->slot[best].fn;
        void *const arg = tp->slot[best].arg;
        if (tp->slot[best].period != 0u) {
            missed = (now - tp->slot[best].deadline) / tp->slot[best].period;
            tp->slot[best].deadline += (missed + 1u) * tp->slot[best].period;  /* now future */
        } else {
            tp->slot[best].used = false;
        }
        fn(arg, missed);
        ran++;
    }
}

bool tp_next_due(const tpool_t *tp, uint32_t *ticks)
{
    const uint32_t now = tp->clock(tp->clock_ctx);
    uint32_t best = 0u;
    bool found = false;
    for (unsigned i = 0; i < TP_CAPACITY; i++) {
        if (tp->slot[i].used) {
            uint32_t d = tp->slot[i].deadline;
            uint32_t left = at_or_before(d, now) ? 0u : d - now;
            if (!found || left < best) {
                best = left;
                found = true;
            }
        }
    }
    if (found) {
        *ticks = best;
    }
    return found;
}

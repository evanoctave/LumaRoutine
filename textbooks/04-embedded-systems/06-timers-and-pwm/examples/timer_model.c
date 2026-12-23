#include "timer_model.h"

static void update_event(timer_model_t *t)
{
    t->arr_active = t->arr;
    t->ccr_active = t->ccr;
}

void tm_init(timer_model_t *t, uint16_t arr, uint16_t ccr)
{
    t->arr = arr;
    t->ccr = ccr;
    t->cnt = 0u;
    t->down = false;
    update_event(t);
}

void tm_write_arr(timer_model_t *t, uint16_t arr)
{
    t->arr = arr;
    if (!t->arpe) {
        t->arr_active = arr;    /* unbuffered: takes effect under the running counter */
    }
}

void tm_write_ccr(timer_model_t *t, uint16_t ccr)
{
    t->ccr = ccr;
    if (!t->ocpe) {
        t->ccr_active = ccr;
    }
}

bool tm_output(const timer_model_t *t)
{
    /* Up: active while CNT < CCR. Down (center-aligned): active while CNT <= CCR. */
    bool active = t->down ? (t->cnt <= t->ccr_active) : (t->cnt < t->ccr_active);
    return t->mode2 ? !active : active;
}

bool tm_step(timer_model_t *t)
{
    if (!t->center) {
        if (t->cnt == t->arr_active) {   /* equality, not >=: that is the hardware's trap */
            t->cnt = 0u;
            update_event(t);
            return true;
        }
        t->cnt++;                        /* wraps 0xFFFF -> 0 if ARR was moved below CNT */
        return false;
    }
    if (!t->down) {                      /* 0,1,...,ARR-1, then ARR,...,1 */
        t->cnt++;
        if (t->cnt == t->arr_active) {
            t->down = true;
            update_event(t);             /* overflow */
            return true;
        }
        return false;
    }
    t->cnt--;
    if (t->cnt == 0u) {
        t->down = false;
        update_event(t);                 /* underflow */
        return true;
    }
    return false;
}

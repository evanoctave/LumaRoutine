/* Three debouncers. See debounce.h for the contract of each. */
#include "debounce.h"

/* ---- 1. lock-out ---------------------------------------------------------------------- */
void db_lockout_init(db_lockout_t *d, bool initial, uint32_t lockout_ms)
{
    d->state = initial;
    d->locked = false;
    d->changed_at_ms = 0u;
    d->lockout_ms = lockout_ms;
}

bool db_lockout_update(db_lockout_t *d, bool raw, uint32_t now_ms)
{
    /* Unsigned subtraction is modulo 2^32, so `now - then` is the elapsed time even when the
     * counter has wrapped between the two readings. Never compare `now > then + timeout`. */
    if (d->locked && (uint32_t)(now_ms - d->changed_at_ms) >= d->lockout_ms) {
        d->locked = false;
    }
    if (!d->locked && raw != d->state) {
        d->state = raw;              /* believe the first edge at once ... */
        d->changed_at_ms = now_ms;
        d->locked = true;            /* ... and stop listening while the contact bounces */
    }
    return d->state;
}

/* ---- 2. integrator -------------------------------------------------------------------- */
void db_integrator_init(db_integrator_t *d, bool initial, uint8_t max)
{
    d->max = (max == 0u) ? 1u : max;
    d->state = initial;
    d->count = initial ? d->max : 0u;
}

bool db_integrator_update(db_integrator_t *d, bool raw)
{
    if (raw) {
        if (d->count < d->max) { d->count++; }
    } else {
        if (d->count > 0u) { d->count--; }
    }
    /* Hysteresis: the output changes only at the rails, so a count hovering in the middle
     * (bounce, noise) never moves it. */
    if (d->count == d->max) {
        d->state = true;
    } else if (d->count == 0u) {
        d->state = false;
    }
    return d->state;
}

/* ---- 3. state machine ----------------------------------------------------------------- */
void db_fsm_init(db_fsm_t *d, uint8_t confirm_samples)
{
    d->state = DB_RELEASED;
    d->count = 0u;
    d->confirm = (confirm_samples == 0u) ? 1u : confirm_samples;
}

db_event_t db_fsm_update(db_fsm_t *d, bool raw)
{
    switch (d->state) {
    case DB_RELEASED:
        if (raw) {
            d->count = 1u;
            d->state = DB_PRESS_PENDING;
        }
        break;
    case DB_PRESS_PENDING:
        if (!raw) {
            d->state = DB_RELEASED;          /* it was a bounce or a glitch: start over */
        } else if (d->count < 255u) {
            d->count++;
        }
        break;
    case DB_PRESSED:
        if (!raw) {
            d->count = 1u;
            d->state = DB_RELEASE_PENDING;
        }
        break;
    case DB_RELEASE_PENDING:
        if (raw) {
            d->state = DB_PRESSED;
        } else if (d->count < 255u) {
            d->count++;
        }
        break;
    default:                                 /* corrupted state: fail safe to "released" */
        d->state = DB_RELEASED;
        break;
    }

    /* Confirmation is checked after the transition so that confirm = 1 accepts the first sample. */
    if (d->state == DB_PRESS_PENDING && d->count >= d->confirm) {
        d->state = DB_PRESSED;
        return DB_EVENT_PRESS;
    }
    if (d->state == DB_RELEASE_PENDING && d->count >= d->confirm) {
        d->state = DB_RELEASED;
        return DB_EVENT_RELEASE;
    }
    return DB_EVENT_NONE;
}

bool db_fsm_is_pressed(const db_fsm_t *d)
{
    return d->state == DB_PRESSED || d->state == DB_RELEASE_PENDING;
}

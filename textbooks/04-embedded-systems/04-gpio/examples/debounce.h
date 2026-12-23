/**
 * @file debounce.h
 * @brief Three debouncing strategies for one mechanical contact, small enough to compare.
 *
 * All three take the RAW logical state of the contact (true = contact closed / "pressed";
 * translate active-low wiring before calling) and return a cleaned-up state.
 *
 *   db_lockout    time-based: act on the first change, then ignore the input for a while
 *   db_integrator counter: a saturating up/down counter must reach a rail to flip the output
 *   db_fsm        state machine: N consecutive agreeing samples confirm a change; emits events
 *
 * db_integrator and db_fsm must be called at a FIXED sample period (for example from a 1 ms
 * tick); db_lockout takes timestamps and tolerates irregular calls. No dynamic allocation.
 */
#ifndef ENGOS_DEBOUNCE_H
#define ENGOS_DEBOUNCE_H

#include <stdbool.h>
#include <stdint.h>

/* ---- 1. lock-out ---------------------------------------------------------------------- */
typedef struct {
    bool     state;          /**< debounced state */
    bool     locked;         /**< true while changes are being ignored */
    uint32_t changed_at_ms;  /**< time of the last accepted change */
    uint32_t lockout_ms;
} db_lockout_t;

void db_lockout_init(db_lockout_t *d, bool initial, uint32_t lockout_ms);

/** @param now_ms free-running millisecond counter; wrap-around at 2^32 is handled. */
bool db_lockout_update(db_lockout_t *d, bool raw, uint32_t now_ms);

/* ---- 2. integrator -------------------------------------------------------------------- */
typedef struct {
    uint8_t count;           /**< 0 .. max */
    uint8_t max;             /**< samples needed to cross from one rail to the other */
    bool    state;
} db_integrator_t;

/** @param max 1..255; with a 1 ms sample period, max = 10 gives a 10 ms minimum response time. */
void db_integrator_init(db_integrator_t *d, bool initial, uint8_t max);
bool db_integrator_update(db_integrator_t *d, bool raw);

/* ---- 3. state machine ----------------------------------------------------------------- */
typedef enum { DB_RELEASED, DB_PRESS_PENDING, DB_PRESSED, DB_RELEASE_PENDING } db_fsm_state_t;
typedef enum { DB_EVENT_NONE, DB_EVENT_PRESS, DB_EVENT_RELEASE } db_event_t;

typedef struct {
    db_fsm_state_t state;
    uint8_t        count;    /**< consecutive samples seen in the pending state */
    uint8_t        confirm;  /**< consecutive samples required */
} db_fsm_t;

/** @param confirm_samples 1..255 consecutive agreeing samples required to accept a change. */
void db_fsm_init(db_fsm_t *d, uint8_t confirm_samples);

/** @return DB_EVENT_PRESS / DB_EVENT_RELEASE exactly once per accepted change, else DB_EVENT_NONE. */
db_event_t db_fsm_update(db_fsm_t *d, bool raw);
bool db_fsm_is_pressed(const db_fsm_t *d);

#endif /* ENGOS_DEBOUNCE_H */

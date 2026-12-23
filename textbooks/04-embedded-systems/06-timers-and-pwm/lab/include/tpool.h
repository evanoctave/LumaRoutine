/** @file tpool.h
 *  @brief Fixed-capacity software timers over a free-running 32-bit tick counter.
 *  Single context (no interrupt safety), no dynamic allocation.
 *  You may change the private members of tpool_t; keep the public functions.
 */
#ifndef TPOOL_H
#define TPOOL_H

#include <stdbool.h>
#include <stdint.h>

#define TP_CAPACITY 8u
#define TP_INVALID  0u     /**< never a valid handle */

typedef uint32_t tp_handle_t;
typedef uint32_t (*tp_clock_fn)(void *ctx);
/** @param missed  whole periods skipped before this call (0 for one-shot and on-time calls) */
typedef void (*tp_callback_fn)(void *arg, uint32_t missed);

typedef struct {
    tp_clock_fn clock;
    void *clock_ctx;
    struct {
        bool used;
        uint32_t deadline;
        uint32_t period;
        uint32_t generation;
        uint64_t order;        /**< start sequence number, for tie-breaking */
        tp_callback_fn fn;
        void *arg;
    } slot[TP_CAPACITY];
    uint64_t next_order;
} tpool_t;

void tp_init(tpool_t *tp, tp_clock_fn clock, void *clock_ctx);

/** Start a timer due `delay` ticks from now; period 0 means one-shot.
 *  delay and period must be < 2^31. fn must not be NULL.
 *  @return TP_INVALID if the arguments are invalid or all slots are in use. */
tp_handle_t tp_start(tpool_t *tp, uint32_t delay, uint32_t period, tp_callback_fn fn, void *arg);

/** @return true if the handle referred to a live timer, which is now stopped. */
bool tp_cancel(tpool_t *tp, tp_handle_t h);

/** Run every timer that was due when the poll began (timers started during the poll wait for
 *  the next one). Order: earliest deadline first, ties by start order. A one-shot's slot is
 *  free during its callback. A periodic timer is moved to its first grid point after "now"
 *  BEFORE its callback runs. A timer cancelled by an earlier callback does not run.
 *  The caller polls at least every 2^30 ticks.
 *  @return number of callbacks run. */
unsigned tp_poll(tpool_t *tp);

/** Ticks from now until the next deadline (0 if overdue).
 *  @return false if no timer is active (*ticks untouched). */
bool tp_next_due(const tpool_t *tp, uint32_t *ticks);

#endif /* TPOOL_H */

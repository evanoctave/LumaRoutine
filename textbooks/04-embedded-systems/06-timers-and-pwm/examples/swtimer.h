/** @file swtimer.h
 *  @brief Software timers kept in a "delta list": each node stores the ticks remaining AFTER the
 *  node before it expires, so advancing time only ever touches the front of the list.
 *
 *  Not interrupt-safe: call every function from the same context (normally the main loop, fed
 *  with the number of ticks that elapsed since the last call). No dynamic allocation: the caller
 *  owns every swtimer_t and must keep it alive while armed.
 */
#ifndef SWTIMER_H
#define SWTIMER_H

#include <stdbool.h>
#include <stdint.h>

typedef void (*swtimer_fn)(void *arg);

typedef struct swtimer {
    struct swtimer *next;
    uint32_t delta;       /**< ticks after the predecessor expires */
    uint32_t period;      /**< 0 = one-shot                        */
    swtimer_fn fn;
    void *arg;
    bool armed;
} swtimer_t;

typedef struct {
    swtimer_t *head;
} swlist_t;

/** (Re)start `t` to fire `delay` ticks from the current list time. A delay of 0 counts as 1. */
void swtimer_start(swlist_t *l, swtimer_t *t, uint32_t delay, uint32_t period,
                   swtimer_fn fn, void *arg);
/** Disarm `t`. Safe on a timer that is not armed. */
void swtimer_stop(swlist_t *l, swtimer_t *t);
/** Move time forward and run every callback that becomes due, in expiry order. */
void swtimer_advance(swlist_t *l, uint32_t ticks);

#endif /* SWTIMER_H */

/**
 * @file soft_timer.h
 * @brief One-shot software timers, counted down by timer_tick() (1 ms per call).
 *        Main-loop context only; callbacks run inside timer_tick().
 */
#ifndef SOFT_TIMER_H
#define SOFT_TIMER_H

#include <stdint.h>

#define TIMER_MAX 8u

/** Identifies one start of one timer; an id is not valid again after expiry or stop. */
typedef uint32_t timer_id_t;
#define TIMER_NONE ((timer_id_t)0)

typedef void (*timer_fn)(void *arg);

void timer_init(void);

/** Call @p fn (@p arg) on the @p ticks-th call of timer_tick() from now.
 *  @return TIMER_NONE if @p ticks is 0 or all timers are in use. */
timer_id_t timer_start(uint32_t ticks, timer_fn fn, void *arg);

/** Stop a timer: its callback will not be called. TIMER_NONE and old ids are ignored. */
void timer_stop(timer_id_t id);

/** Advance time by one tick and run the callbacks that are due. */
void timer_tick(void);

/** Number of timers started and not yet expired or stopped. */
unsigned timer_running(void);

/** Ticks since timer_init(). */
uint32_t timer_now(void);

#endif /* SOFT_TIMER_H */

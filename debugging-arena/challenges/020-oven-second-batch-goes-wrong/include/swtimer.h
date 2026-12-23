/**
 * @file swtimer.h
 * @brief Periodic software timers driven by a 1 kHz SysTick.
 *
 * The caller owns each swtimer_t; the service only links it into its list. Callbacks run in
 * interrupt context (the SysTick handler), so they must be short and must not block.
 */
#ifndef SWTIMER_H
#define SWTIMER_H

#include <stdbool.h>
#include <stdint.h>

typedef void (*swtimer_fn)(void *ctx);

typedef struct swtimer {
    struct swtimer *next;
    uint32_t        period_ms;
    uint32_t        remaining_ms;
    swtimer_fn      fn;
    void           *ctx;
    bool            active;
} swtimer_t;

/** Start SysTick at 1 kHz. */
void swtimer_init(void);

/** Milliseconds since swtimer_init(). */
uint32_t swtimer_millis(void);

/**
 * @brief Call `fn(ctx)` every `period_ms` until stopped.
 *
 * Starting a timer that is already running restarts it with the new arguments.
 */
void swtimer_start(swtimer_t *t, uint32_t period_ms, swtimer_fn fn, void *ctx);

/** Stop a timer. Stopping a stopped timer does nothing. */
void swtimer_stop(swtimer_t *t);

/** Sleep the core until the next interrupt. */
void swtimer_idle(void);

/** Sleep for `ms` milliseconds. */
void swtimer_sleep_ms(uint32_t ms);

/** Called from the tick interrupt every millisecond; the board may override it. */
void board_tick_hook(void);

#endif /* SWTIMER_H */

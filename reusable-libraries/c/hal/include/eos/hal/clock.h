/**
 * @file clock.h
 * @brief Monotonic time and busy/blocking delays.
 *
 * Both counters are 32 bits and wrap: milliseconds after about 49.7 days, microseconds after
 * about 71.6 minutes. Never compare timestamps with < or >; subtract them as unsigned values,
 * which gives the right elapsed time across one wrap (see ::eos_hal_clock_elapsed).
 *
 * millis and micros are non-blocking and ISR safe. The delays block for at least the requested
 * time and must not be used in an ISR.
 */
#ifndef EOS_HAL_CLOCK_H
#define EOS_HAL_CLOCK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "eos/status.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Operations an implementation provides. */
typedef struct {
    /** Milliseconds since an arbitrary origin. */
    eos_status_t (*millis)(void *ctx, uint32_t *ms);
    /** Microseconds since the same origin. */
    eos_status_t (*micros)(void *ctx, uint32_t *us);
    /** Wait at least @p ms milliseconds. */
    eos_status_t (*delay_ms)(void *ctx, uint32_t ms);
    /** Wait at least @p us microseconds. */
    eos_status_t (*delay_us)(void *ctx, uint32_t us);
} eos_hal_clock_ops_t;

/** A time source. */
typedef struct {
    const eos_hal_clock_ops_t *ops; /**< function table */
    void *ctx;                      /**< implementation state */
} eos_hal_clock_t;

/** Read the millisecond counter. */
static inline eos_status_t eos_hal_clock_millis(const eos_hal_clock_t *clk, uint32_t *ms)
{
    if (clk == NULL || clk->ops == NULL || ms == NULL) {
        return EOS_ERR_ARG;
    }
    if (clk->ops->millis == NULL) {
        return EOS_ERR_UNSUPPORTED;
    }
    return clk->ops->millis(clk->ctx, ms);
}

/** Read the microsecond counter. */
static inline eos_status_t eos_hal_clock_micros(const eos_hal_clock_t *clk, uint32_t *us)
{
    if (clk == NULL || clk->ops == NULL || us == NULL) {
        return EOS_ERR_ARG;
    }
    if (clk->ops->micros == NULL) {
        return EOS_ERR_UNSUPPORTED;
    }
    return clk->ops->micros(clk->ctx, us);
}

/** Block for at least @p ms milliseconds. */
static inline eos_status_t eos_hal_clock_delay_ms(const eos_hal_clock_t *clk, uint32_t ms)
{
    if (clk == NULL || clk->ops == NULL) {
        return EOS_ERR_ARG;
    }
    if (clk->ops->delay_ms == NULL) {
        return EOS_ERR_UNSUPPORTED;
    }
    return clk->ops->delay_ms(clk->ctx, ms);
}

/** Block for at least @p us microseconds. */
static inline eos_status_t eos_hal_clock_delay_us(const eos_hal_clock_t *clk, uint32_t us)
{
    if (clk == NULL || clk->ops == NULL) {
        return EOS_ERR_ARG;
    }
    if (clk->ops->delay_us == NULL) {
        return EOS_ERR_UNSUPPORTED;
    }
    return clk->ops->delay_us(clk->ctx, us);
}

/**
 * @brief Wrap-safe deadline test: has @p duration passed since @p start?
 * Pure, O(1). Valid while the true elapsed time is below 2^32 ticks, in whichever unit all three
 * arguments share.
 */
static inline bool eos_hal_clock_elapsed(uint32_t now, uint32_t start, uint32_t duration)
{
    return (uint32_t)(now - start) >= duration;
}

#ifdef __cplusplus
}
#endif
#endif /* EOS_HAL_CLOCK_H */

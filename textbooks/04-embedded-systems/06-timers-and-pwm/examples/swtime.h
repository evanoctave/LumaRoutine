/** @file swtime.h
 *  @brief Wraparound-safe time arithmetic on a free-running 32-bit tick counter.
 *
 *  All functions take `now` as a parameter instead of reading a global. The caller supplies the
 *  time source (a SysTick counter on the target, a fake variable in a test).
 */
#ifndef SWTIME_H
#define SWTIME_H

#include <stdbool.h>
#include <stdint.h>

/** Ticks elapsed since `start`. Correct across counter wrap if the true interval is < 2^32. */
static inline uint32_t ticks_since(uint32_t now, uint32_t start)
{
    return (uint32_t)(now - start);   /* unsigned arithmetic is modulo 2^32 by definition */
}

/** A timeout stored as (start, duration): valid for any duration up to UINT32_MAX. */
typedef struct {
    uint32_t start;
    uint32_t duration;
} sw_timeout_t;

static inline sw_timeout_t timeout_begin(uint32_t now, uint32_t duration)
{
    sw_timeout_t t = { now, duration };
    return t;
}

static inline bool timeout_expired(sw_timeout_t t, uint32_t now)
{
    return ticks_since(now, t.start) >= t.duration;
}

/** Ticks still to wait; 0 once expired. */
static inline uint32_t timeout_remaining(sw_timeout_t t, uint32_t now)
{
    uint32_t e = ticks_since(now, t.start);
    return (e >= t.duration) ? 0u : t.duration - e;
}

/** Absolute-deadline form. Correct only if deadline is less than 2^31 ticks away (either side).
 *  "now is at or after deadline" <=> the modular distance now-deadline is in the lower half. */
static inline bool deadline_reached(uint32_t now, uint32_t deadline)
{
    return (uint32_t)(now - deadline) < 0x80000000u;
}

#endif /* SWTIME_H */

/**
 * @file timing.h
 * @brief Time without an operating system: wraparound-safe ticks, timeouts, software timers,
 *        an execution-time stopwatch and a token-bucket rate limiter.
 *
 * Everything is built on one idea. A *tick* is an unsigned 32-bit counter that some clock
 * increments at a fixed rate (a 1 kHz SysTick interrupt, a free-running hardware timer, a
 * monotonic operating-system clock). The counter overflows - at 1 kHz after 49.7 days - and
 * goes back to 0. Code that compares raw tick values (`if (now >= deadline)`) works on the bench
 * and fails in the field on the day of the overflow. Code that only ever looks at *differences*
 * (`now - start`, computed in unsigned arithmetic) is correct across the overflow, because
 * unsigned subtraction in C is defined modulo 2^32 (C11 6.2.5 paragraph 9).
 *
 * The price is a valid range, which every function below states:
 *
 *  - an **elapsed time** (`now - since`) is right as long as fewer than 2^32 ticks really passed;
 *  - an **ordering** of two instants ("is `a` before `b`?", "has the deadline passed?") is right
 *    as long as the two instants are less than 2^31 ticks apart. Past that distance "before" and
 *    "after" swap silently.
 *
 * | tick period | 2^32 ticks (elapsed) | 2^31 ticks (ordering) |
 * |-------------|----------------------|-----------------------|
 * | 1 us        | 71.6 minutes         | 35.8 minutes          |
 * | 1 ms        | 49.7 days            | 24.9 days             |
 * | 10 ms       | 497 days             | 248.6 days            |
 *
 * The clock is a function pointer supplied by the user (::eos_timing_clock_t). The library never
 * reads a hardware register or calls an operating system itself, so the same code runs on a
 * microcontroller, on a host (see `eos/timing_host.h`) and in unit tests with the fake clock
 * declared at the end of this file.
 *
 * Requirements: `<stdint.h>`, `<stddef.h>`, `<stdbool.h>` only. No dynamic allocation. No global
 * state. The stopwatch's mean uses one 64-bit by 32-bit division (a compiler-runtime call on
 * Cortex-M, see ::eos_timing_stopwatch_stats).
 *
 * Concurrency in one sentence: no object here locks anything; each object must be used from one
 * context at a time (see the README section "Concurrency and interrupt safety").
 */
#ifndef EOS_TIMING_H
#define EOS_TIMING_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "eos/status.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================================
 * Ticks
 * ========================================================================================== */

/** A point in time or a duration, counted in ticks of a user-defined clock. Wraps at 2^32. */
typedef uint32_t eos_timing_tick_t;

/** Largest tick value; the tick after it is 0. */
#define EOS_TIMING_TICK_MAX ((eos_timing_tick_t)UINT32_MAX)

/** Half of the tick range (2^31). Two instants this far apart or more cannot be ordered. */
#define EOS_TIMING_HALF_RANGE ((eos_timing_tick_t)0x80000000u)

/**
 * @brief Ticks elapsed from `since` to `now`.
 *
 * Correct across the 2^32 wraparound provided fewer than 2^32 ticks really elapsed. Example with
 * 1 ms ticks: `since = 0xFFFFFFF0`, `now = 0x00000010` gives 0x20 = 32 ms, which is the truth.
 *
 * The cast is not decoration: on a platform where `int` is wider than 32 bits the operands would
 * be promoted to (signed) `int` and the difference could be negative. Converting back to the
 * unsigned tick type reduces it modulo 2^32 again (C11 6.3.1.3), so the result is the same
 * everywhere.
 *
 * O(1), never blocks, safe in an interrupt handler.
 */
static inline eos_timing_tick_t eos_timing_elapsed(eos_timing_tick_t now, eos_timing_tick_t since)
{
    return (eos_timing_tick_t)(now - since);
}

/**
 * @brief Has `deadline` been reached? True when `now` is at or after `deadline`.
 *
 * Valid while `now` and `deadline` are less than 2^31 ticks apart: a deadline more than 2^31
 * ticks in the future is reported as already passed, and one more than 2^31 ticks in the past as
 * not yet reached. Keep every delay well below ::EOS_TIMING_HALF_RANGE and test deadlines often.
 *
 * O(1), never blocks, safe in an interrupt handler.
 */
static inline bool eos_timing_deadline_passed(eos_timing_tick_t now, eos_timing_tick_t deadline)
{
    return eos_timing_elapsed(now, deadline) < EOS_TIMING_HALF_RANGE;
}

/**
 * @brief Order two instants.
 * @return -1 when `a` is before `b`, 0 when equal, +1 when `a` is after `b`.
 *
 * Valid while `a` and `b` are less than 2^31 ticks apart. At a distance of exactly 2^31 the
 * question has no answer; this function then returns -1 for both argument orders.
 *
 * Written with unsigned comparisons instead of the common `(int32_t)(a - b)` because converting
 * an out-of-range value to a signed type is implementation-defined in C11 (6.3.1.3 paragraph 3).
 *
 * O(1), never blocks, safe in an interrupt handler.
 */
static inline int eos_timing_compare(eos_timing_tick_t a, eos_timing_tick_t b)
{
    const eos_timing_tick_t ahead = eos_timing_elapsed(a, b); /* how far a is after b */
    if (ahead == 0u) {
        return 0;
    }
    return (ahead < EOS_TIMING_HALF_RANGE) ? 1 : -1;
}

/**
 * @brief Ticks from `now` until `deadline`; 0 when the deadline has been reached.
 *
 * Same valid range as ::eos_timing_deadline_passed. O(1), safe in an interrupt handler.
 */
static inline eos_timing_tick_t eos_timing_until(eos_timing_tick_t now, eos_timing_tick_t deadline)
{
    return eos_timing_deadline_passed(now, deadline) ? 0u : eos_timing_elapsed(deadline, now);
}

/* ============================================================================================
 * Clock source
 * ========================================================================================== */

/**
 * @brief User-supplied function that returns the current tick count.
 *
 * It must be monotonic modulo 2^32 (count up, wrap to 0, never jump backwards) and cheap. If any
 * object of this library is used in an interrupt handler, this function must be safe there too.
 * On a 32-bit microcontroller, returning a `volatile uint32_t` that the tick interrupt increments
 * is a single aligned load and therefore atomic; on an 8- or 16-bit target, reading a 32-bit
 * counter takes several instructions and the function must mask the interrupt or read twice.
 *
 * @param ctx the pointer given to ::eos_timing_clock_init.
 */
typedef eos_timing_tick_t (*eos_timing_now_fn)(void *ctx);

/** A clock: a function and its context. Objects below keep a pointer to one of these. */
typedef struct eos_timing_clock {
    eos_timing_now_fn now; /**< tick source; never NULL after a successful init */
    void *ctx;             /**< passed back to `now` unchanged */
} eos_timing_clock_t;

/**
 * @brief Bind a clock object to a tick source.
 * @return EOS_OK, or EOS_ERR_ARG when `clk` or `now` is NULL.
 *
 * The clock object must outlive every timeout, timer set, stopwatch and bucket that points at it.
 * O(1), never blocks.
 */
eos_status_t eos_timing_clock_init(eos_timing_clock_t *clk, eos_timing_now_fn now, void *ctx);

/**
 * @brief Read a clock.
 * @return the current tick, or 0 when `clk` is NULL or was never initialised.
 *
 * O(1) plus the cost of the user's function. Safe in an interrupt handler when that function is.
 */
eos_timing_tick_t eos_timing_now(const eos_timing_clock_t *clk);

/* ============================================================================================
 * Timeout: "has this much time passed since I started waiting?"
 * ========================================================================================== */

/**
 * A one-shot timeout. Caller-owned; 16 bytes on a 32-bit target. Treat the fields as private.
 *
 * It stores the start instant and the duration rather than a deadline, and tests
 * `elapsed >= duration`. That form is correct for any duration up to 2^32 - 1 ticks (twice the
 * range of a stored deadline, which is limited by the ordering rule above).
 */
typedef struct eos_timing_timeout {
    const eos_timing_clock_t *clk; /**< NULL until started */
    eos_timing_tick_t start;       /**< tick at which the timeout was (re)started */
    eos_timing_tick_t duration;    /**< ticks from start to expiry */
    bool expired;                  /**< latched: once seen expired, stays expired */
} eos_timing_timeout_t;

/**
 * @brief Start (or restart with new parameters) a timeout of `duration` ticks from now.
 * @return EOS_OK, or EOS_ERR_ARG when `t` or `clk` is NULL or `clk` is not initialised.
 *
 * A duration of 0 is already expired. Tick granularity applies: the real time until expiry is
 * between `duration - 1` and `duration` tick periods, because the start falls somewhere inside a
 * tick. Ask for one tick more than the minimum you need. O(1), never blocks.
 */
eos_status_t eos_timing_timeout_start(eos_timing_timeout_t *t, const eos_timing_clock_t *clk,
                                      eos_timing_tick_t duration);

/**
 * @brief Restart with the same clock and duration, counting from now.
 * @return EOS_OK, or EOS_ERR_ARG when `t` is NULL or was never started.
 */
eos_status_t eos_timing_timeout_restart(eos_timing_timeout_t *t);

/**
 * @brief Has the timeout expired?
 * @return true once `duration` ticks have elapsed since the start. Also true for a NULL or
 *         never-started timeout: a wait that cannot be evaluated must not wait forever.
 *
 * The answer is **latched**. Without the latch, a timeout that is polled forever (a "link is
 * down" check in a main loop, say) would report *not expired* again for `duration` ticks every
 * time the tick counter came back around to the start value - once every 49.7 days at 1 kHz.
 * The latch needs to see the expiry once, so poll at least once every `2^32 - duration` ticks.
 *
 * O(1), never blocks. Writes to `*t`, so do not share one timeout between contexts.
 */
bool eos_timing_timeout_expired(eos_timing_timeout_t *t);

/**
 * @brief Ticks left before expiry; 0 once expired (and for a NULL or never-started timeout).
 *
 * Latches the expiry like ::eos_timing_timeout_expired. O(1), never blocks.
 */
eos_timing_tick_t eos_timing_timeout_remaining(eos_timing_timeout_t *t);

/* ============================================================================================
 * Software timers: callbacks at a future tick, one-shot or periodic
 * ========================================================================================== */

/** Longest delay or period a software timer accepts: 2^30 ticks (12.4 days at 1 kHz). */
#define EOS_TIMING_TIMER_MAX_DELAY ((eos_timing_tick_t)0x40000000u)

struct eos_timing_timer;
struct eos_timing_timers;

/**
 * @brief Timer callback. Runs inside ::eos_timing_timers_process, in whatever context called it.
 *
 * The callback may start, restart or stop any timer of the same set, including `timer` itself.
 * It must not call ::eos_timing_timers_process (a nested call does nothing and returns 0).
 */
typedef void (*eos_timing_timer_fn)(struct eos_timing_timer *timer, void *ctx);

/**
 * One software timer. Caller-owned (28 bytes on a 32-bit target); it must stay valid while it is
 * active, so a timer is normally a `static` object or a member of a long-lived struct, not a
 * local variable. Treat the fields as private.
 */
typedef struct eos_timing_timer {
    struct eos_timing_timer *next;   /**< intrusive list link */
    struct eos_timing_timers *owner; /**< set that currently holds the timer; NULL when idle */
    eos_timing_timer_fn fn;          /**< callback; never NULL after init */
    void *ctx;                       /**< passed to the callback */
    eos_timing_tick_t deadline;      /**< tick of the next expiry (valid while active) */
    eos_timing_tick_t period;        /**< ticks between expiries; 0 means one-shot */
    uint32_t overruns;               /**< periods skipped because processing was late */
} eos_timing_timer_t;

/**
 * A set of timers that share one clock. Caller-owned (16 bytes on a 32-bit target). The set does
 * not own storage for timers: it links the caller's ::eos_timing_timer_t objects into a list
 * sorted by deadline. Treat the fields as private.
 */
typedef struct eos_timing_timers {
    const eos_timing_clock_t *clk; /**< tick source for every timer in the set */
    eos_timing_timer_t *armed;     /**< active timers, earliest deadline first */
    eos_timing_timer_t *due;       /**< expired timers detached by process(), not yet fired */
    bool processing;               /**< true while process() is running (re-entry guard) */
} eos_timing_timers_t;

/**
 * @brief Initialise an empty timer set bound to a clock.
 * @return EOS_OK, or EOS_ERR_ARG when an argument is NULL or `clk` is not initialised.
 */
eos_status_t eos_timing_timers_init(eos_timing_timers_t *timers, const eos_timing_clock_t *clk);

/**
 * @brief Initialise an idle timer with its callback.
 * @return EOS_OK, or EOS_ERR_ARG when `timer` or `fn` is NULL.
 *
 * Call it once per timer before the first start. Never call it on a timer that is active: that
 * would cut the list it is linked into. Stop the timer first.
 */
eos_status_t eos_timing_timer_init(eos_timing_timer_t *timer, eos_timing_timer_fn fn, void *ctx);

/**
 * @brief Arm a timer to fire once, `delay` ticks from now.
 *
 * Starting a timer that is already active re-arms it with the new delay (the "kick" idiom used
 * for inactivity timeouts). A delay of 0 fires on the next ::eos_timing_timers_process call.
 *
 * @return EOS_OK; EOS_ERR_ARG for a NULL or uninitialised argument; EOS_ERR_RANGE when
 *         `delay > EOS_TIMING_TIMER_MAX_DELAY`; EOS_ERR_STATE when the timer is active in a
 *         different set.
 *
 * O(n) in the number of active timers (sorted insertion). Never blocks. Not interrupt-safe
 * against other calls on the same set - see the README.
 */
eos_status_t eos_timing_timer_start_once(eos_timing_timers_t *timers, eos_timing_timer_t *timer,
                                         eos_timing_tick_t delay);

/**
 * @brief Arm a timer to fire every `period` ticks; the first expiry is one period from now.
 *
 * Periodic timers do not drift: each new deadline is computed from the *previous deadline*, not
 * from the time the callback happened to run, so a callback that runs 3 ticks late is followed
 * by an interval that is 3 ticks shorter and the long-term rate is exactly one call per period.
 * See ::eos_timing_timers_process for what happens when processing is late by a period or more.
 *
 * @return EOS_OK; EOS_ERR_ARG for a NULL or uninitialised argument; EOS_ERR_RANGE when `period`
 *         is 0 or greater than EOS_TIMING_TIMER_MAX_DELAY; EOS_ERR_STATE when the timer is active
 *         in a different set.
 *
 * O(n) in the number of active timers. Never blocks.
 */
eos_status_t eos_timing_timer_start_periodic(eos_timing_timers_t *timers, eos_timing_timer_t *timer,
                                             eos_timing_tick_t period);

/**
 * @brief Disarm a timer. Stopping an idle timer is not an error.
 * @return EOS_OK; EOS_ERR_ARG for a NULL argument; EOS_ERR_STATE when the timer is active in a
 *         different set.
 *
 * After it returns the callback will not run again until the timer is restarted. O(n).
 */
eos_status_t eos_timing_timer_stop(eos_timing_timers_t *timers, eos_timing_timer_t *timer);

/**
 * @brief Is the timer armed (waiting to fire)? False for NULL.
 *
 * A one-shot timer is already inactive when its callback runs; a periodic one is still active.
 */
bool eos_timing_timer_is_active(const eos_timing_timer_t *timer);

/**
 * @brief Total periods a periodic timer has skipped because processing was late. 0 for NULL.
 *
 * The count is cleared by each start. It saturates at UINT32_MAX.
 */
uint32_t eos_timing_timer_overruns(const eos_timing_timer_t *timer);

/**
 * @brief Fire every timer whose deadline has been reached. Call it from the main loop (or from a
 *        tick interrupt, with the consequences described in the README).
 *
 * The clock is read once at entry. Every timer that is due at that instant fires **exactly once**,
 * in deadline order (timers with equal deadlines fire in the order they were armed). Timers that
 * callbacks start during the call are not examined until the next call, so one call does a
 * bounded amount of work: at most as many callbacks as there were active timers at entry.
 *
 * **Late-call policy (no bursts).** If the call comes so late that a periodic timer has missed
 * one or more whole periods, the callback still runs only once. The skipped periods are added to
 * the timer's overrun counter (::eos_timing_timer_overruns) and the next deadline is the first
 * point of the original schedule that lies in the future - the phase is kept, the backlog is
 * dropped. A main loop that stalls for a second therefore does not come back to a thousand queued
 * 1 ms callbacks. Code that must account for every period reads the overrun counter.
 *
 * **Valid range.** Call this at least once every 2^30 ticks (12.4 days at 1 kHz): the sorted list
 * relies on all deadlines lying within 2^31 ticks of each other.
 *
 * @return the number of callbacks that ran; 0 for a NULL or uninitialised set and for a nested
 *         call from inside a callback.
 *
 * O(k + r*n): k timers due, r of them periodic and re-inserted into a list of n. When nothing is
 * due the cost is one clock read and one comparison. Never blocks (unless a callback does).
 */
size_t eos_timing_timers_process(eos_timing_timers_t *timers);

/**
 * @brief Ticks until the earliest armed timer is due (0 when one is already due).
 *
 * Use it to decide how long the processor may sleep before the next ::eos_timing_timers_process.
 *
 * @return EOS_OK and `*ticks_until`; EOS_ERR_EMPTY when no timer is armed (`*ticks_until` is not
 *         written); EOS_ERR_ARG for a NULL or uninitialised argument.
 *
 * O(1) plus one clock read.
 */
eos_status_t eos_timing_timers_next(const eos_timing_timers_t *timers,
                                    eos_timing_tick_t *ticks_until);

/* ============================================================================================
 * Stopwatch: execution-time statistics
 * ========================================================================================== */

/** Result of ::eos_timing_stopwatch_stats. All durations are in ticks of the stopwatch's clock. */
typedef struct eos_timing_stats {
    uint32_t count;         /**< number of samples the mean is computed over */
    eos_timing_tick_t last; /**< most recent sample */
    eos_timing_tick_t min;  /**< shortest sample */
    eos_timing_tick_t max;  /**< longest sample */
    eos_timing_tick_t mean; /**< arithmetic mean, rounded to the nearest tick */
} eos_timing_stats_t;

/**
 * Measures how long a piece of code takes, over many runs. Caller-owned (40 bytes on a 32-bit
 * target). Treat the fields as private.
 *
 * Resolution is one tick of the clock you give it: with a 1 ms tick, everything shorter than a
 * millisecond measures as 0 or 1. Use a microsecond clock or a cycle counter for short code.
 */
typedef struct eos_timing_stopwatch {
    const eos_timing_clock_t *clk; /**< tick source */
    uint64_t total;                /**< sum of the samples counted in `count` */
    eos_timing_tick_t started_at;  /**< tick of the last start (valid while running) */
    eos_timing_tick_t last;        /**< most recent sample */
    eos_timing_tick_t min;         /**< shortest sample */
    eos_timing_tick_t max;         /**< longest sample */
    uint32_t count;                /**< samples accumulated into `total` */
    bool running;                  /**< true between start and stop */
} eos_timing_stopwatch_t;

/**
 * @brief Initialise a stopwatch with no samples.
 * @return EOS_OK, or EOS_ERR_ARG when an argument is NULL or `clk` is not initialised.
 */
eos_status_t eos_timing_stopwatch_init(eos_timing_stopwatch_t *sw, const eos_timing_clock_t *clk);

/**
 * @brief Begin a measurement. Starting a running stopwatch discards the measurement in progress.
 * @return EOS_OK, or EOS_ERR_ARG for a NULL or uninitialised stopwatch.
 *
 * O(1), never blocks, one clock read.
 */
eos_status_t eos_timing_stopwatch_start(eos_timing_stopwatch_t *sw);

/**
 * @brief End the measurement and add it to the statistics.
 * @return EOS_OK; EOS_ERR_STATE when the stopwatch is not running; EOS_ERR_ARG for NULL.
 *
 * The sample is right when the measured code took fewer than 2^32 ticks. O(1), never blocks.
 */
eos_status_t eos_timing_stopwatch_stop(eos_timing_stopwatch_t *sw);

/**
 * @brief Add a duration measured elsewhere (a hardware capture, a cycle counter) as a sample.
 * @return EOS_OK, or EOS_ERR_ARG for a NULL or uninitialised stopwatch.
 *
 * After UINT32_MAX samples the count and the sum stop growing, so the mean freezes; last, min
 * and max keep updating. O(1), never blocks.
 */
eos_status_t eos_timing_stopwatch_record(eos_timing_stopwatch_t *sw, eos_timing_tick_t duration);

/**
 * @brief Discard all samples and any measurement in progress; keep the clock.
 * @return EOS_OK, or EOS_ERR_ARG for a NULL or uninitialised stopwatch.
 */
eos_status_t eos_timing_stopwatch_reset(eos_timing_stopwatch_t *sw);

/**
 * @brief Read the statistics.
 * @return EOS_OK and `*out`; EOS_ERR_EMPTY when there are no samples yet (`*out` is not written);
 *         EOS_ERR_ARG for a NULL argument.
 *
 * Performs one 64-bit by 32-bit division for the mean. A Cortex-M has no instruction for that:
 * the compiler emits a call to its runtime (`__aeabi_uldivmod` in libgcc), which costs flash and
 * some hundreds of cycles. Call this from reporting code, not from the code being measured.
 * O(1), never blocks.
 */
eos_status_t eos_timing_stopwatch_stats(const eos_timing_stopwatch_t *sw, eos_timing_stats_t *out);

/* ============================================================================================
 * Token-bucket rate limiter
 * ========================================================================================== */

/**
 * A token bucket: it holds at most `capacity` tokens, gains `refill_tokens` tokens every
 * `refill_period` ticks, and an action is allowed only when it can pay for itself in tokens.
 * `capacity` is the burst you tolerate; `refill_tokens / refill_period` is the sustained rate.
 * Caller-owned (24 bytes on a 32-bit target). Treat the fields as private.
 *
 * Tokens are added only at multiples of `refill_period` counted from the initialisation instant,
 * and the remainder of a partial period is carried forward, so the long-term rate is exact. In
 * any window of T ticks at most `capacity + refill_tokens * (T / refill_period + 1)` tokens can
 * be taken.
 */
typedef struct eos_timing_bucket {
    const eos_timing_clock_t *clk;   /**< tick source */
    uint32_t capacity;               /**< maximum tokens held */
    uint32_t tokens;                 /**< tokens available as of `last_refill` */
    uint32_t refill_tokens;          /**< tokens added per refill period */
    eos_timing_tick_t refill_period; /**< ticks between refills */
    eos_timing_tick_t last_refill;   /**< tick of the last refill point accounted for */
} eos_timing_bucket_t;

/**
 * @brief Initialise a bucket. It starts **full**.
 *
 * To start empty instead (nothing allowed until the first refill), take `capacity` tokens right
 * after initialising.
 *
 * @return EOS_OK, or EOS_ERR_ARG when a pointer is NULL, `clk` is not initialised, or any of
 *         `capacity`, `refill_tokens`, `refill_period` is 0.
 */
eos_status_t eos_timing_bucket_init(eos_timing_bucket_t *bucket, const eos_timing_clock_t *clk,
                                    uint32_t capacity, uint32_t refill_tokens,
                                    eos_timing_tick_t refill_period);

/**
 * @brief Take `n` tokens if they are all available (all or nothing).
 * @return EOS_OK when the tokens were taken (always for `n == 0`); EOS_ERR_AGAIN when fewer than
 *         `n` are available now - nothing is taken, try later; EOS_ERR_RANGE when
 *         `n > capacity`, which can never succeed; EOS_ERR_ARG for a NULL or uninitialised bucket.
 *
 * Call it (or ::eos_timing_bucket_available) at least once every 2^32 ticks, otherwise the
 * elapsed time used for the refill wraps and up to one bucket of tokens is lost.
 *
 * O(1), never blocks. One clock read; one 32-bit division only when at least one refill period
 * has passed since the previous call.
 */
eos_status_t eos_timing_bucket_take(eos_timing_bucket_t *bucket, uint32_t n);

/**
 * @brief Tokens available now, after accounting for the time that has passed. 0 for NULL.
 *
 * O(1), never blocks. Updates the bucket, hence the non-const pointer.
 */
uint32_t eos_timing_bucket_available(eos_timing_bucket_t *bucket);

/* ============================================================================================
 * Fake clock for tests and simulations
 * ========================================================================================== */

/**
 * A clock whose time moves only when the test says so. It makes time-dependent code
 * deterministic and lets a test cross the 2^32 wraparound in zero real seconds.
 */
typedef struct eos_timing_fake {
    eos_timing_tick_t now; /**< the tick the fake clock currently reports */
} eos_timing_fake_t;

/**
 * @brief Initialise a fake clock at tick `start` and bind `clk` to it.
 * @return EOS_OK, or EOS_ERR_ARG when a pointer is NULL.
 */
eos_status_t eos_timing_fake_init(eos_timing_fake_t *fake, eos_timing_clock_t *clk,
                                  eos_timing_tick_t start);

/** @brief The ::eos_timing_now_fn of a fake clock; `ctx` is the ::eos_timing_fake_t. 0 for NULL. */
eos_timing_tick_t eos_timing_fake_now(void *ctx);

/** @brief Jump to an absolute tick (may move backwards: tests of misbehaving clocks need that). */
void eos_timing_fake_set(eos_timing_fake_t *fake, eos_timing_tick_t now);

/** @brief Move forward by `delta` ticks, wrapping at 2^32 like a real counter. */
void eos_timing_fake_advance(eos_timing_fake_t *fake, eos_timing_tick_t delta);

#ifdef __cplusplus
}
#endif

#endif /* EOS_TIMING_H */

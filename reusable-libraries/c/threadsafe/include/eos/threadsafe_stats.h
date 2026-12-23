/**
 * @file threadsafe_stats.h
 * @brief A set of statistics counters that any number of threads (and interrupt handlers) may
 *        update without a lock.
 *
 * Typical use: one enum names the counters, one static array holds them, and every part of
 * the program bumps "frames received", "CRC errors", "longest queue depth" as it goes. A
 * reporting thread reads or drains them now and then.
 *
 * Every operation is a single atomic instruction sequence on one counter. Consequences:
 *  - no increment is ever lost, however many contexts update the same counter;
 *  - each counter is individually exact, but two counters are NOT updated or read together:
 *    a snapshot may show `frames = 10, bytes = 900` while frame 11 is half accounted for.
 *
 * No OS is involved: the only requirement is C11 <stdatomic.h> with a lock-free counter type.
 */
#ifndef EOS_THREADSAFE_STATS_H
#define EOS_THREADSAFE_STATS_H

#include <stddef.h>
#include <stdint.h>

#include <stdatomic.h>

#include "eos/status.h"

/**
 * @typedef eos_threadsafe_stats_value_t
 * Value type of a counter: the widest unsigned type whose atomics are always lock-free on the
 * target. 64 bits where the CPU can do that (x86-64, AArch64); 32 bits elsewhere (for example
 * Cortex-M, where a 64-bit atomic would be implemented with a hidden lock and would no longer
 * be safe in an interrupt handler). Counters wrap to 0 past ::EOS_THREADSAFE_STATS_VALUE_MAX.
 */
#if ATOMIC_LLONG_LOCK_FREE == 2
typedef uint64_t eos_threadsafe_stats_value_t;
#define EOS_THREADSAFE_STATS_VALUE_MAX UINT64_MAX
#else
typedef uint32_t eos_threadsafe_stats_value_t;
#define EOS_THREADSAFE_STATS_VALUE_MAX UINT32_MAX
#endif

#ifdef __cplusplus
extern "C" {
#endif

/** Storage of one counter. Declare an array of these and pass it to init. */
typedef struct eos_threadsafe_stats_cell {
    _Atomic(eos_threadsafe_stats_value_t) value;
} eos_threadsafe_stats_cell_t;

/** A counter set: a view onto a caller-owned array of cells. */
typedef struct eos_threadsafe_stats {
    eos_threadsafe_stats_cell_t *cells; /**< caller-owned array */
    size_t count;                       /**< number of cells */
} eos_threadsafe_stats_t;

/**
 * @brief Bind a counter set to an array of cells and zero every counter.
 * @param stats counter set object.
 * @param cells array of @p count cells; must outlive @p stats.
 * @param count number of counters, at least 1.
 * @retval EOS_OK      ready.
 * @retval EOS_ERR_ARG NULL pointer or @p count is 0.
 * @note O(count). Must complete before any other context uses @p stats.
 */
eos_status_t eos_threadsafe_stats_init(eos_threadsafe_stats_t *stats,
                                       eos_threadsafe_stats_cell_t *cells, size_t count);

/**
 * @brief Add @p delta to counter @p index (wrapping past the maximum).
 * @retval EOS_OK        added.
 * @retval EOS_ERR_ARG   @p stats is NULL.
 * @retval EOS_ERR_RANGE @p index is not below the number of counters.
 * @note O(1), lock-free, never blocks. ISR-safe. Any number of concurrent callers.
 */
eos_status_t eos_threadsafe_stats_add(eos_threadsafe_stats_t *stats, size_t index,
                                      eos_threadsafe_stats_value_t delta);

/**
 * @brief Add 1 to counter @p index. Same contract as eos_threadsafe_stats_add().
 */
eos_status_t eos_threadsafe_stats_inc(eos_threadsafe_stats_t *stats, size_t index);

/**
 * @brief Overwrite counter @p index with @p value (for "current level" style statistics).
 * @retval EOS_OK        stored.
 * @retval EOS_ERR_ARG   @p stats is NULL.
 * @retval EOS_ERR_RANGE @p index out of range.
 * @note O(1), lock-free. ISR-safe. Concurrent sets: one of them wins.
 */
eos_status_t eos_threadsafe_stats_set(eos_threadsafe_stats_t *stats, size_t index,
                                      eos_threadsafe_stats_value_t value);

/**
 * @brief Raise counter @p index to @p sample if @p sample is larger (a high-water mark).
 * @retval EOS_OK        the counter is now at least @p sample.
 * @retval EOS_ERR_ARG   @p stats is NULL.
 * @retval EOS_ERR_RANGE @p index out of range.
 * @note Lock-free: a compare-and-swap loop that repeats only when another context changed the
 *       counter in between, so some caller always makes progress. ISR-safe. With concurrent
 *       callers the final value is the largest sample of all of them.
 */
eos_status_t eos_threadsafe_stats_update_max(eos_threadsafe_stats_t *stats, size_t index,
                                             eos_threadsafe_stats_value_t sample);

/**
 * @brief Read counter @p index.
 * @param[out] value receives the value; unchanged on error.
 * @retval EOS_OK        @p value is set.
 * @retval EOS_ERR_ARG   @p stats or @p value is NULL.
 * @retval EOS_ERR_RANGE @p index out of range.
 * @note O(1), lock-free. ISR-safe.
 */
eos_status_t eos_threadsafe_stats_get(const eos_threadsafe_stats_t *stats, size_t index,
                                      eos_threadsafe_stats_value_t *value);

/**
 * @brief Read counter @p index and reset it to 0 in one atomic step.
 *
 * Use this for periodic reporting ("events since the last report"). Reading with get and then
 * zeroing with set would lose every increment that lands between the two calls; here an
 * increment is counted either in this result or in the next one, never in neither.
 *
 * @param[out] value receives the value the counter had; unchanged on error.
 * @retval EOS_OK        @p value is set and the counter restarted from 0.
 * @retval EOS_ERR_ARG   @p stats or @p value is NULL.
 * @retval EOS_ERR_RANGE @p index out of range.
 * @note O(1), lock-free. ISR-safe.
 */
eos_status_t eos_threadsafe_stats_take(eos_threadsafe_stats_t *stats, size_t index,
                                       eos_threadsafe_stats_value_t *value);

/**
 * @brief Copy all counters into @p out, in index order.
 * @param stats   counter set.
 * @param[out] out     array that receives the values.
 * @param out_len number of elements @p out can hold; must be at least the number of counters.
 * @retval EOS_OK      the first `count` elements of @p out are set.
 * @retval EOS_ERR_ARG NULL pointer or @p out_len too small (nothing is written).
 * @note O(count). Each value is read atomically, but the copy as a whole is not one instant
 *       in time: counters keep moving while it is taken.
 */
eos_status_t eos_threadsafe_stats_snapshot(const eos_threadsafe_stats_t *stats,
                                           eos_threadsafe_stats_value_t *out, size_t out_len);

/**
 * @brief Set every counter to 0.
 * @retval EOS_OK      done.
 * @retval EOS_ERR_ARG @p stats is NULL.
 * @note O(count). Counter by counter, not all at once; concurrent updates are not lost but
 *       land either before or after "their" counter's reset.
 */
eos_status_t eos_threadsafe_stats_reset(eos_threadsafe_stats_t *stats);

/**
 * @brief Number of counters in the set (0 when @p stats is NULL).
 */
size_t eos_threadsafe_stats_count(const eos_threadsafe_stats_t *stats);

#ifdef __cplusplus
}
#endif

#endif /* EOS_THREADSAFE_STATS_H */

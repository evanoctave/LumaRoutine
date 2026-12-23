/**
 * @file threadsafe_stats.c
 * @brief Atomic statistics counters.
 *
 * ## Why every operation here uses memory_order_relaxed
 *
 * A memory ordering stronger than relaxed is needed when an atomic operation must *order
 * other memory* - when one thread publishes data through the atomic and another must see that
 * data (the SPSC queue's index stores are the example). A statistics counter publishes
 * nothing but itself. What it needs is that the read-modify-write is indivisible, so that two
 * concurrent `+1` never collapse into one, and atomicity is given by every ordering,
 * including relaxed.
 *
 * What relaxed does NOT give: a reader is not guaranteed to see an increment the instant
 * after it was made on another core, and it sees no ordering between different counters.
 * Both are acceptable for statistics. A total read after the writer threads were joined is
 * exact, because join itself synchronises.
 *
 * (On x86 the choice makes no difference to the generated code for fetch_add: `lock xadd` is
 * a full barrier anyway. On Arm it avoids barrier instructions around the exclusive-access
 * loop.)
 */
#include "eos/threadsafe_stats.h"

#include "eos/compiler.h"

/* The header picked a 64-bit counter only where that is lock-free; make the promise explicit
 * for the 32-bit case too, so that an exotic target fails to compile instead of silently
 * getting a hidden lock that would deadlock inside an interrupt handler. */
#if ATOMIC_LLONG_LOCK_FREE != 2
EOS_STATIC_ASSERT(ATOMIC_INT_LOCK_FREE == 2,
                  "eos_threadsafe_stats needs lock-free 32-bit atomics on this target");
#endif

/* Common argument check: a usable set and an index inside it. */
static eos_status_t check_index(const eos_threadsafe_stats_t *stats, size_t index)
{
    if (stats == NULL) {
        return EOS_ERR_ARG;
    }
    return (index < stats->count) ? EOS_OK : EOS_ERR_RANGE;
}

eos_status_t eos_threadsafe_stats_init(eos_threadsafe_stats_t *stats,
                                       eos_threadsafe_stats_cell_t *cells, size_t count)
{
    if ((stats == NULL) || (cells == NULL) || (count == 0u)) {
        return EOS_ERR_ARG;
    }
    for (size_t i = 0; i < count; i++) {
        atomic_init(&cells[i].value, 0u);
    }
    stats->cells = cells;
    stats->count = count;
    return EOS_OK;
}

eos_status_t eos_threadsafe_stats_add(eos_threadsafe_stats_t *stats, size_t index,
                                      eos_threadsafe_stats_value_t delta)
{
    const eos_status_t st = check_index(stats, index);
    if (st != EOS_OK) {
        return st;
    }
    /* One indivisible load-add-store. Unsigned, so overflow wraps and is well defined. */
    (void)atomic_fetch_add_explicit(&stats->cells[index].value, delta, memory_order_relaxed);
    return EOS_OK;
}

eos_status_t eos_threadsafe_stats_inc(eos_threadsafe_stats_t *stats, size_t index)
{
    return eos_threadsafe_stats_add(stats, index, 1u);
}

eos_status_t eos_threadsafe_stats_set(eos_threadsafe_stats_t *stats, size_t index,
                                      eos_threadsafe_stats_value_t value)
{
    const eos_status_t st = check_index(stats, index);
    if (st != EOS_OK) {
        return st;
    }
    atomic_store_explicit(&stats->cells[index].value, value, memory_order_relaxed);
    return EOS_OK;
}

eos_status_t eos_threadsafe_stats_update_max(eos_threadsafe_stats_t *stats, size_t index,
                                             eos_threadsafe_stats_value_t sample)
{
    const eos_status_t st = check_index(stats, index);
    if (st != EOS_OK) {
        return st;
    }
    /* "Read, compare, maybe write" is three steps; another context can raise the counter in
     * between, and a plain store would then overwrite its larger value with our smaller one.
     * Compare-and-swap writes only if the counter still holds the value we based the decision
     * on. When it does not, the call fails and - this is the useful part - refreshes `seen`
     * with the current value, so the loop re-decides with fresh data.
     *
     * `weak` may also fail spuriously (on Arm, when the exclusive reservation is lost for an
     * unrelated reason); inside a retry loop that costs one extra iteration and lets the
     * compiler emit a tighter loop than `strong` would. */
    eos_threadsafe_stats_value_t seen =
        atomic_load_explicit(&stats->cells[index].value, memory_order_relaxed);
    while ((sample > seen) &&
           !atomic_compare_exchange_weak_explicit(&stats->cells[index].value, &seen, sample,
                                                  memory_order_relaxed, memory_order_relaxed)) {
    }
    return EOS_OK;
}

eos_status_t eos_threadsafe_stats_get(const eos_threadsafe_stats_t *stats, size_t index,
                                      eos_threadsafe_stats_value_t *value)
{
    if (value == NULL) {
        return EOS_ERR_ARG;
    }
    const eos_status_t st = check_index(stats, index);
    if (st != EOS_OK) {
        return st;
    }
    *value = atomic_load_explicit(&stats->cells[index].value, memory_order_relaxed);
    return EOS_OK;
}

eos_status_t eos_threadsafe_stats_take(eos_threadsafe_stats_t *stats, size_t index,
                                       eos_threadsafe_stats_value_t *value)
{
    if (value == NULL) {
        return EOS_ERR_ARG;
    }
    const eos_status_t st = check_index(stats, index);
    if (st != EOS_OK) {
        return st;
    }
    /* exchange = "store 0 and tell me what was there" as one step, so an increment racing
     * with it lands either in the returned value or in the fresh counter - never nowhere. */
    *value = atomic_exchange_explicit(&stats->cells[index].value, 0u, memory_order_relaxed);
    return EOS_OK;
}

eos_status_t eos_threadsafe_stats_snapshot(const eos_threadsafe_stats_t *stats,
                                           eos_threadsafe_stats_value_t *out, size_t out_len)
{
    if ((stats == NULL) || (out == NULL) || (out_len < stats->count)) {
        return EOS_ERR_ARG;
    }
    for (size_t i = 0; i < stats->count; i++) {
        out[i] = atomic_load_explicit(&stats->cells[i].value, memory_order_relaxed);
    }
    return EOS_OK;
}

eos_status_t eos_threadsafe_stats_reset(eos_threadsafe_stats_t *stats)
{
    if (stats == NULL) {
        return EOS_ERR_ARG;
    }
    for (size_t i = 0; i < stats->count; i++) {
        atomic_store_explicit(&stats->cells[i].value, 0u, memory_order_relaxed);
    }
    return EOS_OK;
}

size_t eos_threadsafe_stats_count(const eos_threadsafe_stats_t *stats)
{
    return (stats == NULL) ? 0u : stats->count;
}

/**
 * @file timing_stopwatch.c
 * @brief Execution-time statistics: last, minimum, maximum and mean of a series of durations.
 */
#include "eos/timing.h"

static bool stopwatch_is_valid(const eos_timing_stopwatch_t *sw)
{
    return (sw != NULL) && (sw->clk != NULL);
}

static void clear_samples(eos_timing_stopwatch_t *sw)
{
    sw->total = 0u;
    sw->started_at = 0u;
    sw->last = 0u;
    sw->min = 0u;
    sw->max = 0u;
    sw->count = 0u;
    sw->running = false;
}

eos_status_t eos_timing_stopwatch_init(eos_timing_stopwatch_t *sw, const eos_timing_clock_t *clk)
{
    if ((sw == NULL) || (clk == NULL) || (clk->now == NULL)) {
        return EOS_ERR_ARG;
    }
    sw->clk = clk;
    clear_samples(sw);
    return EOS_OK;
}

eos_status_t eos_timing_stopwatch_reset(eos_timing_stopwatch_t *sw)
{
    if (!stopwatch_is_valid(sw)) {
        return EOS_ERR_ARG;
    }
    clear_samples(sw);
    return EOS_OK;
}

eos_status_t eos_timing_stopwatch_start(eos_timing_stopwatch_t *sw)
{
    if (!stopwatch_is_valid(sw)) {
        return EOS_ERR_ARG;
    }
    sw->started_at = eos_timing_now(sw->clk);
    sw->running = true;
    return EOS_OK;
}

eos_status_t eos_timing_stopwatch_record(eos_timing_stopwatch_t *sw, eos_timing_tick_t duration)
{
    if (!stopwatch_is_valid(sw)) {
        return EOS_ERR_ARG;
    }
    /* The first sample defines both min and max: a minimum that started at 0 would never move. */
    const bool first = (sw->count == 0u);
    sw->last = duration;
    if (first || (duration < sw->min)) {
        sw->min = duration;
    }
    if (first || (duration > sw->max)) {
        sw->max = duration;
    }
    /* Freeze the mean instead of letting the 32-bit count wrap to 0 and corrupt it. The 64-bit
     * sum cannot overflow first: UINT32_MAX samples of at most UINT32_MAX ticks is below 2^64. */
    if (sw->count != UINT32_MAX) {
        sw->count++;
        sw->total += duration;
    }
    return EOS_OK;
}

eos_status_t eos_timing_stopwatch_stop(eos_timing_stopwatch_t *sw)
{
    if (!stopwatch_is_valid(sw)) {
        return EOS_ERR_ARG;
    }
    if (!sw->running) {
        return EOS_ERR_STATE;
    }
    sw->running = false;
    return eos_timing_stopwatch_record(sw,
                                       eos_timing_elapsed(eos_timing_now(sw->clk), sw->started_at));
}

eos_status_t eos_timing_stopwatch_stats(const eos_timing_stopwatch_t *sw, eos_timing_stats_t *out)
{
    if (!stopwatch_is_valid(sw) || (out == NULL)) {
        return EOS_ERR_ARG;
    }
    if (sw->count == 0u) {
        return EOS_ERR_EMPTY;
    }
    out->count = sw->count;
    out->last = sw->last;
    out->min = sw->min;
    out->max = sw->max;
    /* Adding half the divisor first rounds to nearest instead of always down. The quotient fits
     * in 32 bits because a mean cannot exceed the largest sample. */
    out->mean = (eos_timing_tick_t)((sw->total + (sw->count / 2u)) / sw->count);
    return EOS_OK;
}

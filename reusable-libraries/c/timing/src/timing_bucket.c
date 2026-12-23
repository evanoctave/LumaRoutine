/**
 * @file timing_bucket.c
 * @brief Token-bucket rate limiter with lazy refill: no timer and no interrupt are needed, the
 *        bucket works out what it is owed each time it is asked.
 */
#include "eos/timing.h"

static bool bucket_is_valid(const eos_timing_bucket_t *bucket)
{
    return (bucket != NULL) && (bucket->clk != NULL);
}

/*
 * Credit the tokens for every whole refill period that has passed since `last_refill`.
 *
 * `last_refill` advances by whole periods only - not to `now` - so the fraction of a period that
 * has already elapsed still counts towards the next refill. Setting it to `now` instead would
 * throw that fraction away on every call and a frequently polled bucket would refill too slowly.
 */
static void refill(eos_timing_bucket_t *bucket)
{
    const eos_timing_tick_t now = eos_timing_now(bucket->clk);
    const eos_timing_tick_t elapsed = eos_timing_elapsed(now, bucket->last_refill);
    if (elapsed < bucket->refill_period) {
        return; /* the common case when polled often: no division */
    }
    const eos_timing_tick_t steps = elapsed / bucket->refill_period;
    bucket->last_refill = (eos_timing_tick_t)(bucket->last_refill + (steps * bucket->refill_period));

    /* steps * refill_tokens can exceed 32 bits after a long idle time, so compute it in 64 bits
     * (one UMULL instruction on Cortex-M3 and later) and clamp to the free space. */
    const uint32_t room = bucket->capacity - bucket->tokens;
    const uint64_t earned = (uint64_t)steps * bucket->refill_tokens;
    bucket->tokens = (earned >= room) ? bucket->capacity : (bucket->tokens + (uint32_t)earned);
}

eos_status_t eos_timing_bucket_init(eos_timing_bucket_t *bucket, const eos_timing_clock_t *clk,
                                    uint32_t capacity, uint32_t refill_tokens,
                                    eos_timing_tick_t refill_period)
{
    if ((bucket == NULL) || (clk == NULL) || (clk->now == NULL)) {
        return EOS_ERR_ARG;
    }
    if ((capacity == 0u) || (refill_tokens == 0u) || (refill_period == 0u)) {
        return EOS_ERR_ARG;
    }
    bucket->clk = clk;
    bucket->capacity = capacity;
    bucket->tokens = capacity;
    bucket->refill_tokens = refill_tokens;
    bucket->refill_period = refill_period;
    bucket->last_refill = eos_timing_now(clk);
    return EOS_OK;
}

eos_status_t eos_timing_bucket_take(eos_timing_bucket_t *bucket, uint32_t n)
{
    if (!bucket_is_valid(bucket)) {
        return EOS_ERR_ARG;
    }
    if (n > bucket->capacity) {
        return EOS_ERR_RANGE;
    }
    refill(bucket);
    if (n > bucket->tokens) {
        return EOS_ERR_AGAIN;
    }
    bucket->tokens -= n;
    return EOS_OK;
}

uint32_t eos_timing_bucket_available(eos_timing_bucket_t *bucket)
{
    if (!bucket_is_valid(bucket)) {
        return 0u;
    }
    refill(bucket);
    return bucket->tokens;
}

/**
 * @file timing.c
 * @brief Clock binding, the fake clock and timeout objects. Tick arithmetic itself is inline in
 *        the header because each helper compiles to one or two instructions.
 */
#include "eos/timing.h"

/* A clock is usable when it exists and has a tick source. Shared by every init function. */
static bool clock_is_valid(const eos_timing_clock_t *clk)
{
    return (clk != NULL) && (clk->now != NULL);
}

eos_status_t eos_timing_clock_init(eos_timing_clock_t *clk, eos_timing_now_fn now, void *ctx)
{
    if ((clk == NULL) || (now == NULL)) {
        return EOS_ERR_ARG;
    }
    clk->now = now;
    clk->ctx = ctx;
    return EOS_OK;
}

eos_timing_tick_t eos_timing_now(const eos_timing_clock_t *clk)
{
    if (!clock_is_valid(clk)) {
        return 0u;
    }
    return clk->now(clk->ctx);
}

/* ---- fake clock ---------------------------------------------------------------------------- */

eos_status_t eos_timing_fake_init(eos_timing_fake_t *fake, eos_timing_clock_t *clk,
                                  eos_timing_tick_t start)
{
    if ((fake == NULL) || (clk == NULL)) {
        return EOS_ERR_ARG;
    }
    fake->now = start;
    return eos_timing_clock_init(clk, eos_timing_fake_now, fake);
}

eos_timing_tick_t eos_timing_fake_now(void *ctx)
{
    const eos_timing_fake_t *fake = (const eos_timing_fake_t *)ctx;
    return (fake != NULL) ? fake->now : 0u;
}

void eos_timing_fake_set(eos_timing_fake_t *fake, eos_timing_tick_t now)
{
    if (fake != NULL) {
        fake->now = now;
    }
}

void eos_timing_fake_advance(eos_timing_fake_t *fake, eos_timing_tick_t delta)
{
    if (fake != NULL) {
        fake->now = (eos_timing_tick_t)(fake->now + delta); /* wraps modulo 2^32 on purpose */
    }
}

/* ---- timeout ------------------------------------------------------------------------------- */

eos_status_t eos_timing_timeout_start(eos_timing_timeout_t *t, const eos_timing_clock_t *clk,
                                      eos_timing_tick_t duration)
{
    if ((t == NULL) || !clock_is_valid(clk)) {
        return EOS_ERR_ARG;
    }
    t->clk = clk;
    t->start = eos_timing_now(clk);
    t->duration = duration;
    t->expired = (duration == 0u);
    return EOS_OK;
}

eos_status_t eos_timing_timeout_restart(eos_timing_timeout_t *t)
{
    if ((t == NULL) || (t->clk == NULL)) {
        return EOS_ERR_ARG;
    }
    return eos_timing_timeout_start(t, t->clk, t->duration);
}

eos_timing_tick_t eos_timing_timeout_remaining(eos_timing_timeout_t *t)
{
    if ((t == NULL) || (t->clk == NULL) || t->expired) {
        return 0u;
    }
    const eos_timing_tick_t elapsed = eos_timing_elapsed(eos_timing_now(t->clk), t->start);
    if (elapsed >= t->duration) {
        /* Latch. From here on the answer no longer depends on the tick counter, so it stays
         * right when the counter wraps past the start value again. */
        t->expired = true;
        return 0u;
    }
    return (eos_timing_tick_t)(t->duration - elapsed);
}

bool eos_timing_timeout_expired(eos_timing_timeout_t *t)
{
    return eos_timing_timeout_remaining(t) == 0u;
}

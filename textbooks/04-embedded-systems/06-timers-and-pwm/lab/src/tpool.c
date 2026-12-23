#include "tpool.h"

/* TODO(lab): implement. The stubs only make the tests link. */

void tp_init(tpool_t *tp, tp_clock_fn clock, void *clock_ctx)
{
    (void)tp; (void)clock; (void)clock_ctx;
}

tp_handle_t tp_start(tpool_t *tp, uint32_t delay, uint32_t period, tp_callback_fn fn, void *arg)
{
    (void)tp; (void)delay; (void)period; (void)fn; (void)arg;
    return TP_INVALID;
}

bool tp_cancel(tpool_t *tp, tp_handle_t h)
{
    (void)tp; (void)h;
    return false;
}

unsigned tp_poll(tpool_t *tp)
{
    (void)tp;
    return 0u;
}

bool tp_next_due(const tpool_t *tp, uint32_t *ticks)
{
    (void)tp; (void)ticks;
    return false;
}

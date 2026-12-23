#include "eos/hal/mock/clock.h"

static eos_status_t op_millis(void *ctx, uint32_t *ms)
{
    eos_hal_mock_clock_t *m = ctx;
    *ms = (uint32_t)(m->now_us / 1000u); /* divide first so that it wraps at 2^32 ms */
    m->now_us += m->auto_advance_us;
    return EOS_OK;
}

static eos_status_t op_micros(void *ctx, uint32_t *us)
{
    eos_hal_mock_clock_t *m = ctx;
    *us = (uint32_t)m->now_us;
    m->now_us += m->auto_advance_us;
    return EOS_OK;
}

static eos_status_t op_delay_ms(void *ctx, uint32_t ms)
{
    ((eos_hal_mock_clock_t *)ctx)->now_us += (uint64_t)ms * 1000u;
    return EOS_OK;
}

static eos_status_t op_delay_us(void *ctx, uint32_t us)
{
    ((eos_hal_mock_clock_t *)ctx)->now_us += us;
    return EOS_OK;
}

static const eos_hal_clock_ops_t mock_ops = { op_millis, op_micros, op_delay_ms, op_delay_us };

eos_status_t eos_hal_mock_clock_init(eos_hal_mock_clock_t *m, uint64_t start_us)
{
    if (m == NULL) {
        return EOS_ERR_ARG;
    }
    m->now_us = start_us;
    m->auto_advance_us = 0u;
    return EOS_OK;
}

eos_hal_clock_t eos_hal_mock_clock_iface(eos_hal_mock_clock_t *m)
{
    eos_hal_clock_t h = { m != NULL ? &mock_ops : NULL, m };
    return h;
}

eos_status_t eos_hal_mock_clock_advance(eos_hal_mock_clock_t *m, uint64_t us)
{
    if (m == NULL) {
        return EOS_ERR_ARG;
    }
    m->now_us += us;
    return EOS_OK;
}

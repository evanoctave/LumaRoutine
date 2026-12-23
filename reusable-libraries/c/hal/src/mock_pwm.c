#include "eos/hal/mock/pwm.h"

#include <string.h>

static void record(eos_hal_mock_pwm_t *m, uint32_t channel, bool is_duty, uint32_t value)
{
    if (m->log_count == EOS_HAL_MOCK_PWM_LOG) {
        m->log_dropped++;
        return;
    }
    m->log[m->log_count].channel = channel;
    m->log[m->log_count].is_duty = is_duty;
    m->log[m->log_count].value = value;
    m->log_count++;
}

static eos_status_t op_set_frequency(void *ctx, uint32_t channel, uint32_t hz)
{
    eos_hal_mock_pwm_t *m = ctx;
    if (channel >= EOS_HAL_MOCK_PWM_CHANNELS || hz > m->max_hz) {
        return EOS_ERR_RANGE;
    }
    m->hz[channel] = hz;
    record(m, channel, false, hz);
    return EOS_OK;
}

static eos_status_t op_set_duty(void *ctx, uint32_t channel, uint32_t duty)
{
    eos_hal_mock_pwm_t *m = ctx;
    if (channel >= EOS_HAL_MOCK_PWM_CHANNELS) {
        return EOS_ERR_RANGE;
    }
    if (m->hz[channel] == 0u) {
        return EOS_ERR_STATE;
    }
    m->duty[channel] = duty;
    record(m, channel, true, duty);
    return EOS_OK;
}

static const eos_hal_pwm_ops_t mock_ops = { op_set_frequency, op_set_duty };

eos_status_t eos_hal_mock_pwm_init(eos_hal_mock_pwm_t *m, uint32_t max_hz)
{
    if (m == NULL || max_hz == 0u) {
        return EOS_ERR_ARG;
    }
    memset(m, 0, sizeof *m);
    m->max_hz = max_hz;
    return EOS_OK;
}

eos_hal_pwm_t eos_hal_mock_pwm_iface(eos_hal_mock_pwm_t *m)
{
    eos_hal_pwm_t h = { m != NULL ? &mock_ops : NULL, m };
    return h;
}

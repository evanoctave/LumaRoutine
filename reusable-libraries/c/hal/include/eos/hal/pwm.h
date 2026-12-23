/**
 * @file pwm.h
 * @brief Pulse-width modulation output interface.
 *
 * Duty is in hundredths of a percent (0 = always low, 10000 = always high), so no floating point
 * is needed. A channel needs a frequency before a duty; changing the frequency keeps the duty
 * ratio. Non-blocking, O(1). set_duty may be called from an ISR; set_frequency is for one
 * context (on real timers several channels usually share one frequency).
 */
#ifndef EOS_HAL_PWM_H
#define EOS_HAL_PWM_H

#include <stddef.h>
#include <stdint.h>

#include "eos/status.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Duty value meaning 100 %. */
#define EOS_HAL_PWM_DUTY_MAX 10000u

/** Operations an implementation provides. */
typedef struct {
    /** Set the frequency. EOS_ERR_RANGE: no such channel, or unreachable frequency. */
    eos_status_t (*set_frequency)(void *ctx, uint32_t channel, uint32_t hz);
    /** Set the duty. EOS_ERR_STATE before a frequency, EOS_ERR_RANGE: no such channel. */
    eos_status_t (*set_duty)(void *ctx, uint32_t channel, uint32_t duty);
} eos_hal_pwm_ops_t;

/** A group of PWM channels. */
typedef struct {
    const eos_hal_pwm_ops_t *ops; /**< function table */
    void *ctx;                    /**< implementation state */
} eos_hal_pwm_t;

/** Set the frequency of a channel. EOS_ERR_ARG for NULL or 0 Hz. */
static inline eos_status_t eos_hal_pwm_set_frequency(const eos_hal_pwm_t *pwm, uint32_t channel,
                                                     uint32_t hz)
{
    if (pwm == NULL || pwm->ops == NULL || hz == 0u) {
        return EOS_ERR_ARG;
    }
    if (pwm->ops->set_frequency == NULL) {
        return EOS_ERR_UNSUPPORTED;
    }
    return pwm->ops->set_frequency(pwm->ctx, channel, hz);
}

/** Set the duty of a channel. EOS_ERR_ARG for NULL or duty above EOS_HAL_PWM_DUTY_MAX. */
static inline eos_status_t eos_hal_pwm_set_duty(const eos_hal_pwm_t *pwm, uint32_t channel,
                                                uint32_t duty)
{
    if (pwm == NULL || pwm->ops == NULL || duty > EOS_HAL_PWM_DUTY_MAX) {
        return EOS_ERR_ARG;
    }
    if (pwm->ops->set_duty == NULL) {
        return EOS_ERR_UNSUPPORTED;
    }
    return pwm->ops->set_duty(pwm->ctx, channel, duty);
}

#ifdef __cplusplus
}
#endif
#endif /* EOS_HAL_PWM_H */

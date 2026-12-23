/**
 * @file mock/pwm.h
 * @brief PWM recorder.
 *
 * Host-side test double. Fixed-size storage inside the struct, no allocation, not thread safe.
 * The struct members are public so tests can inspect them; change them only through the calls.
 */
#ifndef EOS_HAL_MOCK_PWM_H
#define EOS_HAL_MOCK_PWM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "eos/hal/pwm.h"

#ifdef __cplusplus
extern "C" {
#endif

#define EOS_HAL_MOCK_PWM_CHANNELS 8u  /**< channels 0..7 exist */
#define EOS_HAL_MOCK_PWM_LOG      64u /**< calls kept */

/** One successful call. */
typedef struct {
    uint32_t channel; /**< channel */
    bool is_duty;     /**< true: duty, false: frequency */
    uint32_t value;   /**< duty or Hz */
} eos_hal_mock_pwm_record_t;

/** Mock PWM group. */
typedef struct {
    uint32_t max_hz;                                    /**< highest frequency accepted */
    uint32_t hz[EOS_HAL_MOCK_PWM_CHANNELS];             /**< 0 until set */
    uint32_t duty[EOS_HAL_MOCK_PWM_CHANNELS];           /**< current duty */
    eos_hal_mock_pwm_record_t log[EOS_HAL_MOCK_PWM_LOG]; /**< oldest first */
    size_t log_count;                                   /**< entries */
    size_t log_dropped;                                 /**< not recorded */
} eos_hal_mock_pwm_t;

/** Reset. EOS_ERR_ARG for NULL or max_hz 0. */
eos_status_t eos_hal_mock_pwm_init(eos_hal_mock_pwm_t *m, uint32_t max_hz);
/** Handle to give to the code under test. */
eos_hal_pwm_t eos_hal_mock_pwm_iface(eos_hal_mock_pwm_t *m);

#ifdef __cplusplus
}
#endif
#endif /* EOS_HAL_MOCK_PWM_H */

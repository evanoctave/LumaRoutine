/**
 * @file mock/gpio.h
 * @brief A table of pins with a level change log and scripted inputs.
 *
 * Host-side test double. Fixed-size storage inside the struct, no allocation, not thread safe.
 * The struct members are public so tests can inspect them; change them only through the calls.
 */
#ifndef EOS_HAL_MOCK_GPIO_H
#define EOS_HAL_MOCK_GPIO_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "eos/hal/gpio.h"

#ifdef __cplusplus
extern "C" {
#endif

#define EOS_HAL_MOCK_GPIO_PINS 32u /**< pins 0..31 exist */
#define EOS_HAL_MOCK_GPIO_LOG  64u /**< level changes kept */

/** One observed change of a configured pin's line level. */
typedef struct {
    uint32_t pin; /**< which pin */
    bool level;   /**< new level */
} eos_hal_mock_gpio_change_t;

/** State of one pin. */
typedef struct {
    bool configured;           /**< configure has succeeded */
    eos_hal_gpio_config_t cfg; /**< last configuration */
    bool latch;                /**< output latch */
    bool driven;               /**< the outside world drives the line */
    bool drive_level;          /**< level it drives */
    const bool *script;        /**< scripted input levels, or NULL */
    size_t script_len;         /**< number of scripted levels */
    size_t script_pos;         /**< next level to apply */
} eos_hal_mock_gpio_pin_t;

/** Mock GPIO controller. */
typedef struct {
    eos_hal_mock_gpio_pin_t pins[EOS_HAL_MOCK_GPIO_PINS];  /**< pin table */
    eos_hal_mock_gpio_change_t log[EOS_HAL_MOCK_GPIO_LOG]; /**< change log, oldest first */
    size_t log_count;                                      /**< entries in the log */
    size_t log_dropped;                                    /**< changes that did not fit */
} eos_hal_mock_gpio_t;

/** Reset: every pin unconfigured, latches low, nothing driven. */
eos_status_t eos_hal_mock_gpio_init(eos_hal_mock_gpio_t *m);
/** Handle to give to the code under test. */
eos_hal_gpio_t eos_hal_mock_gpio_iface(eos_hal_mock_gpio_t *m);
/** Drive a pin from outside (a button, a sensor's ready line). */
eos_status_t eos_hal_mock_gpio_drive(eos_hal_mock_gpio_t *m, uint32_t pin, bool level);
/** Stop driving from outside; also cancels a script. */
eos_status_t eos_hal_mock_gpio_release(eos_hal_mock_gpio_t *m, uint32_t pin);
/**
 * Script an input: each read through the interface first applies the next level; after the last
 * one it stays. @p levels is not copied and must outlive its use. EOS_ERR_ARG if NULL or n is 0.
 */
eos_status_t eos_hal_mock_gpio_script(eos_hal_mock_gpio_t *m, uint32_t pin, const bool *levels,
                                      size_t n);
/**
 * Inspect the line level of a configured pin without consuming the script. An undriven line
 * follows its pull resistor; a floating one reads low here (on hardware it is undefined).
 */
eos_status_t eos_hal_mock_gpio_level(const eos_hal_mock_gpio_t *m, uint32_t pin, bool *level);

#ifdef __cplusplus
}
#endif
#endif /* EOS_HAL_MOCK_GPIO_H */

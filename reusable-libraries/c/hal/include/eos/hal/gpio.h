/**
 * @file gpio.h
 * @brief Digital I/O pin interface.
 *
 * A HAL object is a table of function pointers (::eos_hal_gpio_ops_t) plus an opaque context.
 * Call the inline wrappers, never the pointers: the wrappers reject NULL handles and invalid
 * arguments, so an implementation may assume its arguments are well formed.
 *
 * Pins are numbers whose meaning belongs to the implementation (for example port * 16 + bit).
 * No operation blocks. All are O(1). An implementation must make write and toggle of different
 * pins safe against each other (ISR versus main loop); configure is for initialisation code.
 */
#ifndef EOS_HAL_GPIO_H
#define EOS_HAL_GPIO_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "eos/status.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Pin direction. */
typedef enum { EOS_HAL_GPIO_INPUT, EOS_HAL_GPIO_OUTPUT } eos_hal_gpio_dir_t;
/** Internal pull resistor. */
typedef enum {
    EOS_HAL_GPIO_PULL_NONE, EOS_HAL_GPIO_PULL_UP, EOS_HAL_GPIO_PULL_DOWN
} eos_hal_gpio_pull_t;
/** Output stage; ignored for inputs. Open-drain can only pull low: "high" releases the line. */
typedef enum { EOS_HAL_GPIO_PUSH_PULL, EOS_HAL_GPIO_OPEN_DRAIN } eos_hal_gpio_drive_t;

/** Configuration of one pin. */
typedef struct {
    eos_hal_gpio_dir_t dir;     /**< input or output */
    eos_hal_gpio_pull_t pull;   /**< pull resistor */
    eos_hal_gpio_drive_t drive; /**< output stage */
} eos_hal_gpio_config_t;

/** Operations an implementation provides. All return EOS_ERR_RANGE for a pin that does not exist. */
typedef struct {
    /** Set direction, pull and drive. Keeps the output latch. ISR: no. */
    eos_status_t (*configure)(void *ctx, uint32_t pin, const eos_hal_gpio_config_t *cfg);
    /** Set the output latch. EOS_ERR_STATE if the pin is not a configured output. ISR: yes. */
    eos_status_t (*write)(void *ctx, uint32_t pin, bool level);
    /** Sample the line (inputs and outputs). EOS_ERR_STATE if unconfigured. ISR: yes. */
    eos_status_t (*read)(void *ctx, uint32_t pin, bool *level);
    /** Invert the output latch. EOS_ERR_STATE if not a configured output. ISR: yes. */
    eos_status_t (*toggle)(void *ctx, uint32_t pin);
} eos_hal_gpio_ops_t;

/** A GPIO controller. @c ctx belongs to the implementation and may be NULL. */
typedef struct {
    const eos_hal_gpio_ops_t *ops; /**< function table; must outlive the handle */
    void *ctx;                     /**< passed to every operation */
} eos_hal_gpio_t;

/** Configure a pin. EOS_ERR_ARG on NULL or an out-of-range enum value. */
static inline eos_status_t eos_hal_gpio_configure(const eos_hal_gpio_t *gpio, uint32_t pin,
                                                  const eos_hal_gpio_config_t *cfg)
{
    if (gpio == NULL || gpio->ops == NULL || cfg == NULL ||
        (unsigned)cfg->dir > (unsigned)EOS_HAL_GPIO_OUTPUT ||
        (unsigned)cfg->pull > (unsigned)EOS_HAL_GPIO_PULL_DOWN ||
        (unsigned)cfg->drive > (unsigned)EOS_HAL_GPIO_OPEN_DRAIN) {
        return EOS_ERR_ARG;
    }
    if (gpio->ops->configure == NULL) {
        return EOS_ERR_UNSUPPORTED;
    }
    return gpio->ops->configure(gpio->ctx, pin, cfg);
}

/** Drive an output pin; see ::eos_hal_gpio_ops_t::write. */
static inline eos_status_t eos_hal_gpio_write(const eos_hal_gpio_t *gpio, uint32_t pin, bool level)
{
    if (gpio == NULL || gpio->ops == NULL) {
        return EOS_ERR_ARG;
    }
    if (gpio->ops->write == NULL) {
        return EOS_ERR_UNSUPPORTED;
    }
    return gpio->ops->write(gpio->ctx, pin, level);
}

/** Sample a pin; see ::eos_hal_gpio_ops_t::read. */
static inline eos_status_t eos_hal_gpio_read(const eos_hal_gpio_t *gpio, uint32_t pin, bool *level)
{
    if (gpio == NULL || gpio->ops == NULL || level == NULL) {
        return EOS_ERR_ARG;
    }
    if (gpio->ops->read == NULL) {
        return EOS_ERR_UNSUPPORTED;
    }
    return gpio->ops->read(gpio->ctx, pin, level);
}

/** Invert an output pin; see ::eos_hal_gpio_ops_t::toggle. */
static inline eos_status_t eos_hal_gpio_toggle(const eos_hal_gpio_t *gpio, uint32_t pin)
{
    if (gpio == NULL || gpio->ops == NULL) {
        return EOS_ERR_ARG;
    }
    if (gpio->ops->toggle == NULL) {
        return EOS_ERR_UNSUPPORTED;
    }
    return gpio->ops->toggle(gpio->ctx, pin);
}

#ifdef __cplusplus
}
#endif
#endif /* EOS_HAL_GPIO_H */

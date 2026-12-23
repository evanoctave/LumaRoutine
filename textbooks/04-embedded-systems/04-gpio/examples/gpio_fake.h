/**
 * @file gpio_fake.h
 * @brief Host-side MODEL of one STM32F4 GPIO port for unit tests. It is a model, not silicon.
 *
 * The driver under test writes to `regs` exactly as it would write to the real port. A real
 * port reacts to a write within one bus clock cycle; a struct in RAM does nothing by itself, so
 * the test calls fake_gpio_settle() after each driver call to apply the hardware's reaction:
 *
 *   - BSRR: set bits [15:0] and reset bits [31:16] are applied to ODR (set wins when both are
 *     given for the same pin), then BSRR reads as zero again;
 *   - IDR: recomputed from what the pad would carry given mode, output type, ODR, pull
 *     resistors and whatever the outside world drives.
 *
 * What the model does NOT cover: analog voltages, timing, slew rate, the lock register, the
 * signals of peripherals in alternate-function mode, and clock gating.
 */
#ifndef ENGOS_GPIO_FAKE_H
#define ENGOS_GPIO_FAKE_H

#include <stdint.h>

#include "gpio_regs.h"

typedef struct {
    gpio_regs_t regs;        /**< what the driver sees */
    uint16_t    ext_mask;    /**< pins hard-driven by an external circuit */
    uint16_t    ext_level;   /**< level of those pins */
    uint16_t    float_level; /**< what an undriven, un-pulled pin happens to read (test-chosen "noise") */
} fake_gpio_t;

/** Load the register reset values of RM0390 for port 'A', 'B' or any other letter; nothing external. */
void fake_gpio_reset(fake_gpio_t *f, char port_letter);

/** Apply the hardware's reaction to the writes made since the last call (see file comment). */
void fake_gpio_settle(fake_gpio_t *f);

/** External circuit drives `pin` hard to `level` (a push-pull output of another chip, a closed switch). */
void fake_gpio_drive(fake_gpio_t *f, unsigned pin, int level);

/** External circuit lets go of `pin`. */
void fake_gpio_release(fake_gpio_t *f, unsigned pin);

/** Logic level on each of the 16 pads right now. */
uint16_t fake_gpio_pad_levels(const fake_gpio_t *f);

/** Pins where the MCU drives one level and the external circuit drives the other: a short circuit. */
uint16_t fake_gpio_contention(const fake_gpio_t *f);

#endif /* ENGOS_GPIO_FAKE_H */

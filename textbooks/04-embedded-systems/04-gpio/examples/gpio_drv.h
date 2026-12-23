/**
 * @file gpio_drv.h
 * @brief A deliberately small GPIO driver for one STM32F4 pin at a time.
 *
 * Teaching scope: configure one pin, write it, read it, toggle it. No port-wide operations,
 * no locking, no EXTI. The driver never names a fixed address: the caller passes the register
 * block, which is the real port on the target and a RAM structure in the host tests.
 *
 * No dynamic allocation; no global state; every function is re-entrant except where noted.
 */
#ifndef ENGOS_GPIO_DRV_H
#define ENGOS_GPIO_DRV_H

#include <stdbool.h>
#include <stdint.h>

#include "gpio_regs.h"

typedef enum {
    GPIO_MODE_INPUT     = GPIO_MODER_INPUT,
    GPIO_MODE_OUTPUT    = GPIO_MODER_OUTPUT,
    GPIO_MODE_ALTERNATE = GPIO_MODER_ALTERNATE,
    GPIO_MODE_ANALOG    = GPIO_MODER_ANALOG
} gpio_mode_t;

typedef enum { GPIO_OTYPE_PUSH_PULL = 0, GPIO_OTYPE_OPEN_DRAIN = 1 } gpio_otype_t;

/** OSPEEDR encodings. RM0390 names them low / medium / fast / high speed. */
typedef enum { GPIO_SPEED_LOW = 0, GPIO_SPEED_MEDIUM = 1, GPIO_SPEED_FAST = 2, GPIO_SPEED_HIGH = 3 } gpio_speed_t;

typedef enum { GPIO_PULL_NONE = GPIO_PUPDR_NONE, GPIO_PULL_UP = GPIO_PUPDR_UP, GPIO_PULL_DOWN = GPIO_PUPDR_DOWN } gpio_pull_t;

/** Everything that defines the electrical personality of one pin. */
typedef struct {
    gpio_mode_t  mode;
    gpio_otype_t otype;      /**< meaningful in OUTPUT and ALTERNATE mode */
    gpio_speed_t speed;      /**< meaningful in OUTPUT and ALTERNATE mode */
    gpio_pull_t  pull;
    uint8_t      alternate;  /**< AF number 0..15; meaningful in ALTERNATE mode only */
} gpio_config_t;

/** A pin is a port (register block) plus a bit number. Cheap to copy; pass by value. */
typedef struct {
    gpio_regs_t *port;
    uint8_t      pin;        /**< 0..15 */
} gpio_pin_t;

typedef enum { GPIO_OK = 0, GPIO_ERR_ARG = -1 } gpio_status_t;

/**
 * Enable the bus clock of one port. Must run before any other access to that port: a port whose
 * clock is gated off ignores writes.
 * @param rcc_ahb1enr  address of RCC_AHB1ENR (RCC_AHB1ENR_ADDR on the target)
 * @param port_index   0 for GPIOA ... 7 for GPIOH
 * @return GPIO_OK, or GPIO_ERR_ARG if port_index > 7 or the pointer is NULL
 * Not interrupt-safe by itself: it is a read-modify-write of a register shared by all AHB1
 * peripherals. Call it during single-threaded start-up.
 */
gpio_status_t gpio_clock_enable(volatile uint32_t *rcc_ahb1enr, unsigned port_index);

/**
 * Configure one pin. Fields that belong to other pins are preserved. MODER is written last so
 * that speed, type, pull and alternate-function number are already in place when the pin's
 * role changes. The output latch (ODR) is not touched: call gpio_write() first if an output
 * must start at a defined level.
 * @return GPIO_OK, or GPIO_ERR_ARG (and no register is written) for a NULL pointer, pin > 15,
 *         alternate > 15 or an enum value outside its range.
 */
gpio_status_t gpio_init(gpio_pin_t pin, const gpio_config_t *cfg);

/** Drive the output latch of one pin high or low with a single write to BSRR (interrupt-safe). */
void gpio_write(gpio_pin_t pin, bool level);

/** Level on the pin itself (IDR), not the value last written. */
bool gpio_read(gpio_pin_t pin);

/**
 * Invert the output latch of one pin. Reads ODR, then writes BSRR: safe against other pins of
 * the port changing in between, but two concurrent toggles of the SAME pin can still cancel.
 */
void gpio_toggle(gpio_pin_t pin);

#endif /* ENGOS_GPIO_DRV_H */

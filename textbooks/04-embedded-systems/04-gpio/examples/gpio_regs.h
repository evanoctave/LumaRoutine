/**
 * @file gpio_regs.h
 * @brief STM32F4 GPIO port register block, spelled out by hand so every offset is visible.
 *
 * Field names, order and offsets are those of GPIO_TypeDef in
 * third_party/cmsis/device-stm32f4/stm32f446xx.h. qemu/cmsis_check.c includes the vendor header
 * and proves with _Static_assert that this file agrees with it (offsets, base addresses, bit
 * positions), so a typo here is a build error, not a debugging session.
 *
 * Reference: RM0390, chapter "General-purpose I/Os (GPIO)", section "GPIO registers".
 */
#ifndef ENGOS_GPIO_REGS_H
#define ENGOS_GPIO_REGS_H

#include <stddef.h>
#include <stdint.h>

/** One GPIO port = ten 32-bit registers = 0x28 bytes. `volatile`: every access is a bus access. */
typedef struct {
    volatile uint32_t MODER;   /**< 0x00 mode: 2 bits per pin (input / output / alternate / analog) */
    volatile uint32_t OTYPER;  /**< 0x04 output type: 1 bit per pin (push-pull / open-drain)       */
    volatile uint32_t OSPEEDR; /**< 0x08 output speed: 2 bits per pin (edge rate)                  */
    volatile uint32_t PUPDR;   /**< 0x0C pull resistors: 2 bits per pin (none / up / down)         */
    volatile uint32_t IDR;     /**< 0x10 input data: read-only, bit n = level on pin n             */
    volatile uint32_t ODR;     /**< 0x14 output data latch: bit n = level the driver should drive  */
    volatile uint32_t BSRR;    /**< 0x18 bit set/reset: write-only; [15:0] set, [31:16] reset      */
    volatile uint32_t LCKR;    /**< 0x1C configuration lock                                        */
    volatile uint32_t AFR[2];  /**< 0x20 AFRL (pins 0-7), 0x24 AFRH (pins 8-15): 4 bits per pin    */
} gpio_regs_t;

_Static_assert(offsetof(gpio_regs_t, MODER)   == 0x00, "MODER offset");
_Static_assert(offsetof(gpio_regs_t, OTYPER)  == 0x04, "OTYPER offset");
_Static_assert(offsetof(gpio_regs_t, OSPEEDR) == 0x08, "OSPEEDR offset");
_Static_assert(offsetof(gpio_regs_t, PUPDR)   == 0x0C, "PUPDR offset");
_Static_assert(offsetof(gpio_regs_t, IDR)     == 0x10, "IDR offset");
_Static_assert(offsetof(gpio_regs_t, ODR)     == 0x14, "ODR offset");
_Static_assert(offsetof(gpio_regs_t, BSRR)    == 0x18, "BSRR offset");
_Static_assert(offsetof(gpio_regs_t, LCKR)    == 0x1C, "LCKR offset");
_Static_assert(offsetof(gpio_regs_t, AFR)     == 0x20, "AFR offset");
_Static_assert(sizeof(gpio_regs_t)            == 0x28, "GPIO block size");

/* Bus addresses (STM32F446, AHB1). Port n sits at GPIOA + n * 0x400. */
#define GPIOA_BASE_ADDR   0x40020000u
#define GPIOB_BASE_ADDR   0x40020400u
#define GPIOC_BASE_ADDR   0x40020800u
#define GPIO_PORT_STRIDE  0x400u
#define RCC_AHB1ENR_ADDR  0x40023830u      /* RCC base 0x40023800 + offset 0x30 */

/* RCC_AHB1ENR: bit n enables the clock of port ('A' + n); GPIOAEN is bit 0 ... GPIOHEN is bit 7. */
#define RCC_AHB1ENR_GPIOEN(port_index)  (1u << (port_index))

/* MODER field values (2 bits per pin, at bit 2*pin). */
#define GPIO_MODER_INPUT      0x0u
#define GPIO_MODER_OUTPUT     0x1u
#define GPIO_MODER_ALTERNATE  0x2u
#define GPIO_MODER_ANALOG     0x3u

/* PUPDR field values (2 bits per pin, at bit 2*pin). 0x3 is reserved. */
#define GPIO_PUPDR_NONE       0x0u
#define GPIO_PUPDR_UP         0x1u
#define GPIO_PUPDR_DOWN       0x2u

/* BSRR: writing 1 to bit n sets ODR bit n; writing 1 to bit (n + 16) resets it. Zeros do nothing. */
#define GPIO_BSRR_SET(pin)    (1u << (pin))
#define GPIO_BSRR_RESET(pin)  (1u << ((pin) + 16u))

/* LCKR: bits [15:0] choose the pins, bit 16 (LCKK) is the key bit of the lock sequence. */
#define GPIO_LCKR_KEY         (1u << 16)

#endif /* ENGOS_GPIO_REGS_H */

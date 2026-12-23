/**
 * @file usart_min.h
 * @brief Five register operations on an STM32F4 USART, written to show register-access
 *        technique -- NOT a UART driver (no baud-rate calculation, no receive path, no
 *        interrupts, no error handling; those belong to the UART chapter and to your own
 *        driver library).
 *
 * Every function receives the register block as a parameter instead of using the USART2 /
 * RCC macros. On the target the caller passes USART2 and RCC; in a host test the caller
 * passes the address of an ordinary struct. That one decision is what makes the code
 * testable without hardware.
 *
 * Types, bit names and offsets come from the vendor header stm32f446xx.h.
 */
#ifndef ENGOS_TB403_USART_MIN_H
#define ENGOS_TB403_USART_MIN_H

#include <stdbool.h>
#include <stdint.h>

#include "stm32f446xx.h"

/** USART_CR2 STOP[1:0] encodings (RM0390, USART control register 2). */
enum usart_min_stop {
    USART_MIN_STOP_1   = 0u, /**< 1 stop bit (reset value) */
    USART_MIN_STOP_0_5 = 1u, /**< 0.5 stop bit */
    USART_MIN_STOP_2   = 2u, /**< 2 stop bits */
    USART_MIN_STOP_1_5 = 3u  /**< 1.5 stop bits */
};

/**
 * Enable the USART2 bus clock (RCC_APB1ENR.USART2EN) and read the register back.
 * The read-back is the "dummy read": it guarantees the enable has taken effect on the bus
 * before the caller's next instruction touches the peripheral.
 */
void usart_min_clock_on(RCC_TypeDef *rcc);

/**
 * Program BRR with an already-computed divider and switch the USART and its transmitter on.
 * BRR is written whole (every bit of it belongs to us); CR1 is read-modify-written because
 * it holds other configuration that must survive.
 */
void usart_min_start(USART_TypeDef *u, uint32_t brr);

/** Change the 2-bit STOP field of CR2 without disturbing any other bit of CR2. */
void usart_min_set_stop_bits(USART_TypeDef *u, enum usart_min_stop stop);

/** Read the STOP field back. */
enum usart_min_stop usart_min_get_stop_bits(const USART_TypeDef *u);

/**
 * Clear the "transmission complete" flag. SR.TC is rc_w0: one write with TC = 0 and every
 * other bit = 1, so that no other rc_w0 flag (RXNE, LBD, CTS) is cleared by accident.
 */
void usart_min_clear_tc(USART_TypeDef *u);

/**
 * Send one byte by polling SR.TXE, giving up after `max_polls` reads of SR.
 * @return true if the byte was written to DR, false on timeout (DR is then not written).
 */
bool usart_min_putc(USART_TypeDef *u, char c, uint32_t max_polls);

#endif /* ENGOS_TB403_USART_MIN_H */

/**
 * @file
 * The one example in the drivers layer: fixed pins, no configuration, no error handling. It
 * shows register access; replace it with your own drivers as the project grows.
 */
#ifndef EXAMPLE_LED_UART_H
#define EXAMPLE_LED_UART_H

#include <stdbool.h>
#include <stdint.h>

/** Make PA5 a push-pull output. */
void example_led_init(void);
void example_led_write(bool on);

/** USART2 transmit on PA2 (AF7). @p pclk_hz is the APB1 clock. */
void example_uart_init(uint32_t pclk_hz, uint32_t baud);
/** Blocks until the transmit data register is free. */
void example_uart_write_char(char c);

#endif

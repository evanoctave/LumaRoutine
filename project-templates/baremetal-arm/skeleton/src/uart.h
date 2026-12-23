/** @file Polling transmit-only console. */
#ifndef UART_H
#define UART_H

/** Enable the transmitter. Call once before uart_puts(). */
void uart_init(void);

/** Send a NUL-terminated string, blocking; "\n" is sent as "\r\n". */
void uart_puts(const char *s);

#endif

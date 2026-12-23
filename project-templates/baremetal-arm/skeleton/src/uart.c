/* UART0 of the mps2-an386: an Arm CMSDK APB UART. Register layout: Arm Cortex-M System Design
 * Kit Technical Reference Manual, "APB UART". Base address: Arm Application Note AN386.
 * This is the one file to replace when you move to a real microcontroller. */
#include "uart.h"

#include <stdint.h>

typedef struct {
    volatile uint32_t data;  /* 0x00 */
    volatile uint32_t state; /* 0x04: bit 0 = transmit buffer full */
    volatile uint32_t ctrl;  /* 0x08: bit 0 = transmit enable */
    // cppcheck-suppress unusedStructMember
    volatile uint32_t intr;    /* 0x0C */
    volatile uint32_t bauddiv; /* 0x10: peripheral clock / baud rate, at least 16 */
} cmsdk_uart_t;

#define UART0 ((cmsdk_uart_t *)0x40004000u)
#define STATE_TX_FULL (1u << 0)
#define CTRL_TX_ENABLE (1u << 0)

void uart_init(void) {
    UART0->bauddiv = 217u; /* 25 MHz / 115200; QEMU does not model the bit rate */
    UART0->ctrl = CTRL_TX_ENABLE;
}

static void uart_putc(char c) {
    while ((UART0->state & STATE_TX_FULL) != 0u) {
    }
    UART0->data = (uint32_t)(unsigned char)c;
}

void uart_puts(const char *s) {
    for (; *s != '\0'; ++s) {
        if (*s == '\n') {
            uart_putc('\r');
        }
        uart_putc(*s);
    }
}

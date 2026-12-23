/*
 * Console and exit for QEMU mps2-an385.
 * UART register layout: Arm "Cortex-M System Design Kit Technical Reference Manual", APB UART.
 * UART0 base address: Arm Application Note AN385, memory map.
 */
#include "board.h"

typedef struct {
    volatile uint32_t data;
    volatile uint32_t state;
    volatile uint32_t ctrl;
    /* Unused, but it must be here to put baud_div at the right offset. */
    /* cppcheck-suppress unusedStructMember */
    volatile uint32_t int_status;
    volatile uint32_t baud_div;
} cmsdk_uart_t;

#define UART0 ((cmsdk_uart_t *)0x40004000UL)
#define UART_STATE_TX_FULL (1UL << 0)
#define UART_CTRL_TX_ENABLE (1UL << 0)

void board_init(void) {
    UART0->baud_div = 25000000UL / 115200UL;
    UART0->ctrl = UART_CTRL_TX_ENABLE;
}

void board_write(const char *text) {
    for (; *text != '\0'; text++) {
        while ((UART0->state & UART_STATE_TX_FULL) != 0U) {
        }
        UART0->data = (uint32_t)(unsigned char)*text;
    }
}

void board_write_u32(uint32_t value) {
    char digits[11]; /* 4294967295 and the terminator */
    char *p = &digits[sizeof digits - 1U];

    *p = '\0';
    do {
        p--;
        *p = (char)('0' + (value % 10U));
        value /= 10U;
    } while (value != 0U);
    board_write(p);
}

_Noreturn void board_exit(enum board_exit_status status) {
    /* Arm semihosting SYS_EXIT_EXTENDED with reason ADP_Stopped_ApplicationExit. It needs QEMU's
     * -semihosting-config option or an attached debugger; on a bare board BKPT faults. */
    const uint32_t block[2] = {0x20026UL, (uint32_t)status};
    register uint32_t operation __asm__("r0") = 0x20UL;
    register const uint32_t *argument __asm__("r1") = block;

    __asm__ volatile("bkpt 0xAB" : "+r"(operation) : "r"(argument) : "memory");
    for (;;) {
    }
}

_Noreturn void board_panic(const char *reason) {
    __asm__ volatile("cpsid i");
    board_write("PANIC: ");
    board_write(reason);
    board_write("\n");
    board_exit(BOARD_EXIT_PANIC);
}

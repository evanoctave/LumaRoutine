/* NUCLEO-F446RE: user LED LD2 on PA5; USART2 (PA2) reaches the PC through the ST-LINK virtual
 * COM port. Confirm in UM1724, the STM32 Nucleo-64 board manual. */
#include "board.h"

#include "example_led_uart.h"
#include "stm32f4xx.h"
#ifdef QEMU_SMOKE
#include "semihost.h"
#endif

/* The reset clock is the 16 MHz HSI and nothing here changes it, so APB1 runs at 16 MHz too. */
#define CPU_HZ 16000000u

static volatile uint32_t g_millis;

void SysTick_Handler(void);
void SysTick_Handler(void) {
    ++g_millis;
}

void board_init(void) {
    example_led_init();
    example_uart_init(CPU_HZ, 115200u);
    (void)SysTick_Config(CPU_HZ / 1000u); /* cannot fail: the reload value fits in 24 bits */
}

uint32_t board_millis(void) {
    return g_millis;
}

void board_led_set(bool on) {
    example_led_write(on);
}

void board_console_write(const char *s) {
    for (; *s != '\0'; ++s) {
        if (*s == '\n') {
            example_uart_write_char('\r');
        }
        example_uart_write_char(*s);
    }
}

void board_idle(void) {
    __WFI();
}

#ifdef QEMU_SMOKE
void board_exit(int code) {
    semihost_exit(code);
}
#endif

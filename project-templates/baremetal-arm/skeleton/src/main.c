#include <stdint.h>

#include "format.h"
#include "uart.h"

/* volatile: force real loads, so these lines report what the startup code actually did. */
static volatile uint32_t g_initialised = 1234567890u; /* .data: copied from flash */
static volatile uint32_t g_zeroed;                    /* .bss: cleared */

int main(void) {
    char number[11];

    uart_init();
    uart_puts("hello from {{project_slug}}\n");

    (void)format_u32(g_initialised, number, sizeof number);
    uart_puts("data=");
    uart_puts(number);
    (void)format_u32(g_zeroed, number, sizeof number);
    uart_puts(" bss=");
    uart_puts(number);
    uart_puts("\n");

    return 0; /* becomes the emulator's exit status */
}

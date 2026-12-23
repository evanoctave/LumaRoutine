/* Service port on USART2. */
#include "board.h"
#include "uart_console.h"

void board_init(void)
{
    console_init();
}

void board_write(const char *data, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        if (data[i] == '\n') {
            console_putc('\r');
        }
        console_putc(data[i]);
    }
}

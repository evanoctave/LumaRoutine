/* solutions/ex04/main.c - source behind the nm listing of exercise 4 (DELIBERATELY does not
 * link together with uart.c and log.c; see solutions.md). */
#include <stdint.h>

extern uint32_t tx_count;
void init_uart(void);
void log_write(uint8_t byte);

int main(void)
{
    init_uart();
    log_write(0x55u);
    return (int)tx_count;
}

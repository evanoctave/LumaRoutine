/* solutions/ex04/uart.c - source behind the nm listing of exercise 4 (DELIBERATELY broken:
 * it calls ring_put, which nobody defines, and defines tx_count, which log.c defines too). */
#include <stdint.h>

void ring_put(uint8_t byte); /* declared here, defined nowhere */

uint32_t tx_count = 1;       /* external definition #1 */
static uint8_t rx_buf[16];

static void send_byte(uint8_t byte)
{
    ring_put(byte);
    tx_count++;
}

void init_uart(void)
{
    rx_buf[0] = 0u;
    send_byte(rx_buf[0]);
}

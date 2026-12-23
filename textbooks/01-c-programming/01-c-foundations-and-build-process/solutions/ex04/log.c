/* solutions/ex04/log.c - source behind the nm listing of exercise 4 (DELIBERATELY broken:
 * second external definition of tx_count). */
#include <stdint.h>

uint32_t tx_count = 1;       /* external definition #2: clashes with uart.c */

static void send_byte(uint8_t byte) /* internal linkage: no clash with uart.c's send_byte */
{
    tx_count += byte;
}

void log_write(uint8_t byte)
{
    send_byte(byte);
}

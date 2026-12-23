/* main.c - the same report several ways, to measure what a C library costs in flash.
 *
 *   VARIANT=bare  : no C library; the kit's console_puts()/console_put_u32()
 *   VARIANT=nano  : newlib-nano printf() + malloc()   (--specs=nano.specs)
 *   VARIANT=nanofloat : as nano, with %f support linked in
 *   VARIANT=full  : full newlib printf() + malloc()
 */
#include <stdint.h>
#include "uart_console.h"

#ifdef USE_LIBC
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#endif

static uint32_t g_reading = 2731u;          /* pretend sensor value, millivolts */

int main(void)
{
    console_init();
#ifdef USE_LIBC
    printf("reading = %u mV (0x%04x), %s\n", (unsigned)g_reading, (unsigned)g_reading,
           g_reading > 2500u ? "high" : "normal");

#ifdef USE_FLOAT
    printf("reading = %.3f V\n", (double)g_reading / 1000.0);
#endif

    char *copy = malloc(32);                /* forces _sbrk() to hand out heap */
    if (copy == NULL) {
        printf("malloc failed\n");
        return 1;
    }
    strcpy(copy, "heap works");
    printf("malloc(32) -> %p: \"%s\"\n", (void *)copy, copy);
    free(copy);

    void *huge = malloc(1024u * 1024u);     /* more than the whole RAM: must fail cleanly */
    printf("malloc(1 MiB) -> %s\n", huge == NULL ? "NULL (heap would hit the stack)" : "?!");
    return huge == NULL ? 0 : 1;
#else
    console_puts("reading = ");
    console_put_u32(g_reading);
    console_puts(" mV (");
    console_put_hex32(g_reading);
    console_puts("), ");
    console_puts(g_reading > 2500u ? "high" : "normal");
    console_puts("\n");
    return 0;
#endif
}

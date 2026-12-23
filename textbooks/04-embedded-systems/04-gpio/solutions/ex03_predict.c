/* Solution to exercise 3 (predict the output): the exercise's listing, runnable.
 * Uses the port MODEL of examples/gpio_fake.c; fake_gpio_settle() plays the hardware's part. */
#include <stdio.h>

#include "gpio_fake.h"

static fake_gpio_t port;

static void write_bsrr(uint32_t value)
{
    port.regs.BSRR = value;
    fake_gpio_settle(&port);
    printf("BSRR <- 0x%08X   ODR = 0x%04X   BSRR reads 0x%08X\n",
           (unsigned)value, (unsigned)port.regs.ODR, (unsigned)port.regs.BSRR);
}

int main(void)
{
    fake_gpio_reset(&port, 'C');
    port.regs.ODR = 0x00F0u;
    write_bsrr(0x00FF000Fu);   /* line A */
    write_bsrr(0x00010001u);   /* line B */
    write_bsrr(0x80008000u);   /* line C */
    write_bsrr(0x00000000u);   /* line D */
    write_bsrr(0xFFFF0000u);   /* line E */
    return 0;
}

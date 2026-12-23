/* DELIBERATE UNDEFINED BEHAVIOUR: see "make bug-ub". */
#include <stdint.h>
#include <stdio.h>

struct header {
    uint32_t length;
};

int main(void)
{
    _Alignas(4) uint8_t rx[8] = {0xFF, 0x04, 0x00, 0x00, 0x00};
    /* The header starts one byte into the receive buffer. */
    const struct header *h = (const void *)(rx + 1);
    printf("length = %u\n", (unsigned)h->length); /* misaligned member access */
    return 0;
}

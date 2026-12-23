/* What one particular ABI does with bit-fields. The C standard promises almost
 * none of the numbers printed here: that is the point. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

struct ctrl_bits {
    uint32_t mode : 2;
    uint32_t enable : 1;
    uint32_t channel : 5;
    uint32_t count : 12;
};

struct two_wide {
    uint32_t a : 20;
    uint32_t b : 20; /* does not fit in the 12 bits left over */
};

struct plain {
    int flag : 1; /* signed or unsigned? implementation-defined */
};

#define CTRL_MODE_Pos 0u
#define CTRL_ENABLE_Pos 2u
#define CTRL_CHANNEL_Pos 3u
#define CTRL_COUNT_Pos 8u

int main(void)
{
    struct ctrl_bits b;
    memset(&b, 0, sizeof b);
    b.mode = 2;
    b.enable = 1;
    b.channel = 19;
    b.count = 0xABC;

    uint32_t image = 0;
    _Static_assert(sizeof b == sizeof image, "one storage unit expected");
    memcpy(&image, &b, sizeof image);
    printf("bit-field image : 0x%08x\n", (unsigned)image);

    /* The same word built with masks and shifts: specified on every compiler. */
    uint32_t reg = (2u << CTRL_MODE_Pos) | (1u << CTRL_ENABLE_Pos) |
                   (19u << CTRL_CHANNEL_Pos) | (0xABCu << CTRL_COUNT_Pos);
    printf("mask/shift word : 0x%08x\n", (unsigned)reg);

    printf("sizeof two_wide : %zu\n", sizeof(struct two_wide));

    volatile int one = 1;
    struct plain p = {0};
    p.flag = one;
    printf("plain int :1 after storing 1 reads %d\n", p.flag);
    return 0;
}

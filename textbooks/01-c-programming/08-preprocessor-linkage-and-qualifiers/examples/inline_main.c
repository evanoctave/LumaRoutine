#include <stdio.h>

#include "inline_bits.h"

int main(void)
{
    printf("%u\n", low_byte(0x1234u));
    return 0;
}

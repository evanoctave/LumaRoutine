#include <stdint.h>
#include <stdio.h>

union word {
    uint32_t w;
    uint16_t h[2];
    uint8_t b[4];
};

int main(void)
{
    union word u = {.w = 0x12345678u};
    u.b[0] = 0xFF;
    u.h[1] = 0xABCD;
    printf("w=%08x h0=%04x b3=%02x\n", (unsigned)u.w, (unsigned)u.h[0], (unsigned)u.b[3]);
    return 0;
}

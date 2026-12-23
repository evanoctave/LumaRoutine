/* Integer promotion and precedence surprises. Everything here is defined. */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>

int main(void)
{
    uint8_t x = 0x5A;
    int inverted = ~x;                 /* x is promoted to int first */
    printf("~x as int     : %d (0x%X)\n", inverted, (unsigned)inverted);
    printf("~x == 0xA5    : %d\n", inverted == 0xA5);
    printf("(uint8_t)~x   : 0x%X\n", (unsigned)(uint8_t)~x);

    uint8_t top = 0x80;
    uint32_t placed = (uint32_t)top << 24;   /* cast BEFORE shifting */
    printf("top << 24     : 0x%08" PRIX32 "\n", placed);

    uint64_t a = UINT64_MAX;
    uint64_t b = UINT64_MAX;
    a &= ~1U;                          /* 32-bit mask, zero-extended  */
    b &= ~UINT64_C(1);                 /* 64-bit mask                 */
    printf("a &= ~1U      : 0x%016" PRIX64 "\n", a);
    printf("b &= ~1ULL    : 0x%016" PRIX64 "\n", b);

    unsigned flags = 0x06u;
    unsigned mask = 0x01u;
    printf("(f & m) == 0  : %u\n", (unsigned)((flags & mask) == 0u));
    printf("f & (m == 0)  : %u\n", flags & (unsigned)(mask == 0u));

    unsigned n = 4u;
    printf("1u << (n - 1) : %u\n", 1u << (n - 1u));
    printf("(1u << n) - 1 : %u\n", (1u << n) - 1u);
    return 0;
}

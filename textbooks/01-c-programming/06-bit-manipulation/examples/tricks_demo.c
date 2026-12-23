#include <inttypes.h>
#include <stdio.h>

#include "bittricks.h"

int main(void)
{
    uint32_t x = 0x00B4u;   /* 1011 0100 */
    printf("x                  = 0x%08" PRIX32 "\n", x);
    printf("lowest_set         = 0x%08" PRIX32 "\n", lowest_set(x));
    printf("clear_lowest_set   = 0x%08" PRIX32 "\n", clear_lowest_set(x));
    printf("popcount/ctz/clz   = %u %u %u\n",
           popcount32(x), ctz32(x), clz32(x));
    printf("parity             = %u\n", parity32(x));
    printf("round_up_pow2(x)   = %" PRIu32 "\n", round_up_pow2(x));
    printf("align_up(x, 16)    = 0x%" PRIX32 "\n", align_up(x, 16u));
    printf("bswap32(11223344)  = %08" PRIX32 "\n", bswap32(0x11223344u));
    printf("bitrev32(x)        = %08" PRIX32 "\n", bitrev32(x));
    printf("rotl32(80000001,4) = %08" PRIX32 "\n", rotl32(0x80000001u, 4u));
    printf("\n n  binary gray decoded\n");
    for (uint32_t n = 0; n < 8u; n++) {
        uint32_t g = gray_encode(n);
        printf(" %" PRIu32 "  %u%u%u    %u%u%u  %" PRIu32 "\n", n,
               (unsigned)(n >> 2 & 1u), (unsigned)(n >> 1 & 1u),
               (unsigned)(n & 1u), (unsigned)(g >> 2 & 1u),
               (unsigned)(g >> 1 & 1u), (unsigned)(g & 1u), gray_decode(g));
    }
    return 0;
}

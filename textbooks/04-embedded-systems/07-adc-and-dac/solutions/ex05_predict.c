/* Exercise 5: integer conversion pitfalls. */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>

int main(void)
{
    uint16_t raw = 3001;
    uint16_t a = (uint16_t)(raw * (3300 / 4096));
    uint16_t b = (uint16_t)((uint16_t)(raw * 3300) / 4096);
    uint32_t c = raw * 3300u / 4096u;
    uint32_t d = (raw * 3300u + 2048u) >> 12;
    int32_t e = -5;
    int32_t f = e >> 1; /* implementation-defined for negative values */
    int32_t g = e / 2;

    printf("%u %u %" PRIu32 " %" PRIu32 " %" PRId32 " %" PRId32 "\n",
           (unsigned)a, (unsigned)b, c, d, f, g);
    return 0;
}

#include <inttypes.h>
#include <stdio.h>

#include "timebase.h"

static void show(uint32_t clk, uint32_t hz, uint32_t arr_max)
{
    timebase_t tb;
    printf("clk=%9" PRIu32 " target=%6" PRIu32 " Hz  ", clk, hz);
    if (!timebase_first_fit(clk, hz, arr_max, &tb)) {
        printf("unreachable\n");
        return;
    }
    printf("PSC=%5u ARR=%10" PRIu32 " actual=%12.4f Hz err=%+9.2f ppm steps=%" PRIu64 "\n",
           (unsigned)tb.psc, tb.arr, tb.actual_hz, tb.error_ppm, (uint64_t)tb.arr + 1u);
}

int main(void)
{
    puts("16-bit timer:");
    show(16000000u, 50u, 0xFFFFu);
    show(16000000u, 1u, 0xFFFFu);
    show(16000000u, 1000u, 0xFFFFu);
    show(90000000u, 20000u, 0xFFFFu);
    show(90000000u, 7000u, 0xFFFFu);
    show(16000000u, 12000000u, 0xFFFFu);
    puts("32-bit timer:");
    show(16000000u, 1u, 0xFFFFFFFFu);
    return 0;
}

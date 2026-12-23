/* solutions/lab/src/main.c - reference solution for the chapter 1.01 lab: the ttool program.
 *
 * Reads pairs "ticks tick_hz" from standard input until end of file and prints each as a
 * duration. Exit status 0 on clean end of input, 1 on any invalid input.
 */
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

#include "ticktime.h"

int main(void)
{
    uint64_t ticks;
    uint32_t tick_hz;
    int items;

    /* scanf returns the number of conversions stored: 2 means a complete pair. The space in
     * the format skips any white space (including newlines) between the two numbers. */
    while ((items = scanf("%" SCNu64 " %" SCNu32, &ticks, &tick_hz)) == 2) {
        if (tick_hz == 0u) {
            fprintf(stderr, "ttool: tick rate must not be zero\n");
            return EXIT_FAILURE;
        }
        struct tt_duration d = tt_split(ticks, tick_hz);
        printf("%" PRIu64 " ticks at %" PRIu32 " Hz = %" PRIu64 "d %02" PRIu8 ":%02" PRIu8
               ":%02" PRIu8 ".%03" PRIu16 "\n",
               ticks, tick_hz, d.days, d.hours, d.minutes, d.seconds, d.millis);
    }
    /* EOF before the FIRST number of a pair is the normal way out. Anything else (0 items:
     * not a number; 1 item: the pair is incomplete) is an input error. */
    if (items != EOF) {
        fprintf(stderr, "ttool: bad input\n");
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}

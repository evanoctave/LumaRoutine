/* solutions/ex06_fixed.c - exercise 6: the sensor-statistics program with every format bug
 * fixed. Reads: a name (at most 7 characters), a sample count, then that many samples.
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

int main(void)
{
    uint32_t sample_count;
    int64_t total = 0;
    char name[8];

    printf("Sensor name: ");
    if (scanf("%7s", name) != 1) { /* width = array size - 1: room for the terminator */
        fprintf(stderr, "no name given\n");
        return EXIT_FAILURE;
    }
    printf("How many samples? ");
    if (scanf("%" SCNu32, &sample_count) != 1) { /* matching macro, and the ADDRESS */
        fprintf(stderr, "sample count is not a number\n");
        return EXIT_FAILURE;
    }
    for (uint32_t i = 0; i < sample_count; i++) {
        int16_t v;
        if (scanf("%" SCNd16, &v) != 1) { /* SCNd16 stores exactly 16 bits */
            fprintf(stderr, "sample %" PRIu32 " is missing or not a number\n", i);
            return EXIT_FAILURE;
        }
        total += v;
    }
    if (sample_count == 0u) { /* the mean of nothing: do not divide by zero */
        printf("\n%s: 0 samples\n", name);
        return EXIT_SUCCESS;
    }
    /* One operand is converted to double BEFORE dividing; otherwise the division would be
     * an integer division and %f would be handed an integer. */
    double mean = (double)total / (double)sample_count;
    printf("\n%s: %" PRIu32 " samples, total %" PRId64 ", mean %.2f\n", name, sample_count,
           total, mean);
    return EXIT_SUCCESS;
}

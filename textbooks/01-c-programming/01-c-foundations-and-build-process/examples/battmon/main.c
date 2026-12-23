/* examples/battmon/main.c - read raw ADC codes from stdin, print the battery state.
 *
 * Models a common circuit: Li-ion cell -> 2:1 resistor divider -> 12-bit ADC with a 3.3 V
 * reference. The host program stands in for firmware so that every build stage can be
 * inspected on a PC.
 */
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

#include "adc_scale.h"

#define VREF_MV       3300u /* ADC reference voltage */
#define DIVIDER_RATIO 2u    /* the cell voltage is halved before it reaches the ADC pin */

int main(void)
{
    unsigned int raw; /* "%u" stores through an unsigned int *, so this must be unsigned int */
    int items;

    printf("counts  pin_mV  cell_mV  charge\n");
    while ((items = scanf("%u", &raw)) == 1) {
        if (raw > ADC_FULL_SCALE) {
            fprintf(stderr, "battmon: %u is not a 12-bit code, skipped\n", raw);
            continue;
        }
        uint32_t pin_mv = adc_counts_to_mv((uint16_t)raw, VREF_MV);
        uint32_t cell_mv = pin_mv * DIVIDER_RATIO;
        uint8_t percent = battery_percent(cell_mv);

        printf("%6u  %6" PRIu32 "  %7" PRIu32 "  %5" PRIu8 "%%\n", raw, pin_mv, cell_mv, percent);
    }
    if (items != EOF) { /* scanf returned 0: the next input character cannot start a number */
        fprintf(stderr, "battmon: input is not a number\n");
        return EXIT_FAILURE;
    }
    printf("%" PRIu32 " conversions\n", adc_conversions);
    return EXIT_SUCCESS;
}

/* solutions/sensor_project/src/main.c - exercise 9, fixed. */
#include <inttypes.h>
#include <stdio.h>

#include "config.h"
#include "sensor.h"

int main(void)
{
    /* PRId16 / PRIu32 instead of %d / %u: uint32_t is unsigned long with arm-none-eabi-gcc,
     * where "%u" is a type mismatch that this host's compiler never reports. */
    printf("%" PRId16 " at %" PRIu32 " Hz\n", sensor_scale(700), sample_rate_hz);
    printf("%" PRId16 " %" PRId16 "\n", sensor_scale(20000), sensor_scale(-20000));
    return 0;
}

/* solutions/sensor_project/src/sensor.c - exercise 9, fixed. */
#include "sensor.h"

#include "config.h"

int16_t sensor_scale(int16_t raw)
{
    struct limits l = {.lo = -1000, .hi = 1000};
    /* The original code narrowed the product to int16_t BEFORE clamping, so raw = 20000
     * became 40000 -> -25536 -> clamped to -1000 instead of +1000. Clamp the wide value. */
    return clamp((int32_t)raw * 2, l);
}

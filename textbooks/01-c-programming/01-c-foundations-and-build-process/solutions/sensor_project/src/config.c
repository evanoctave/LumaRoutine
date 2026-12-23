/* solutions/sensor_project/src/config.c - the single definition of everything config.h
 * declares. Including its own header lets the compiler check that the two agree. */
#include "config.h"

uint32_t sample_rate_hz = 1000;

int16_t clamp(int32_t v, struct limits l)
{
    if (v < l.lo) {
        return l.lo;
    }
    if (v > l.hi) {
        return l.hi;
    }
    return (int16_t)v; /* safe: l.lo <= v <= l.hi, and both limits are int16_t */
}

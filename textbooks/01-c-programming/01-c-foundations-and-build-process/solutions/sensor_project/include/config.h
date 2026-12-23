/* solutions/sensor_project/include/config.h - exercise 9, fixed: declarations only. */
#ifndef CONFIG_H
#define CONFIG_H

#include <stdint.h>

/* A type definition belongs in the header: every translation unit needs to see it, and it
 * creates no object or code. The include guard keeps it to one definition per unit. */
struct limits {
    int16_t lo;
    int16_t hi;
};

/* Declaration: "this object exists somewhere". The one definition is in config.c. */
extern uint32_t sample_rate_hz;

/**
 * Limit @p v to the closed range [l.lo, l.hi]. Defined in config.c.
 *
 * The parameter is deliberately wider than the result: a caller can pass an intermediate
 * value that does not fit in int16_t and have it limited BEFORE it is narrowed.
 */
int16_t clamp(int32_t v, struct limits l);

#endif /* CONFIG_H */

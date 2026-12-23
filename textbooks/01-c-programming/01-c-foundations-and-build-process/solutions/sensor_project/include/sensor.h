/* solutions/sensor_project/include/sensor.h - exercise 9, fixed. */
#ifndef SENSOR_H
#define SENSOR_H

#include <stdint.h>

/** Double a raw sample and limit the result to -1000..1000. */
int16_t sensor_scale(int16_t raw);

#endif /* SENSOR_H */

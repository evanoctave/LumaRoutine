/* Temperature control of the extruder barrel, run from a periodic tick. */
#ifndef HEATER_H
#define HEATER_H

#include <stdint.h>

#define TICKS_PER_REPORT  50u
#define TICKS_PER_STEP    20u

typedef struct {
    uint32_t tick;
    int16_t  temperature;   /**< tenths of a degree */
    int16_t  setpoint;      /**< tenths of a degree */
    uint8_t  duty;          /**< heater drive in percent */
    uint8_t  step;          /**< profile point in use */
    uint8_t  running;
} heater_status_t;

/** Called every TICKS_PER_REPORT ticks; NULL disables reporting. */
typedef void (*heater_report_fn)(const heater_status_t *status);

void heater_init(heater_report_fn report);

/** Start the profile at its first point. */
void heater_start(void);

/** One control period. */
void heater_tick(void);

#endif /* HEATER_H */

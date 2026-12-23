/**
 * @file pump.h
 * @brief Peristaltic dosing pump: calibration, dosing and back-pressure trace.
 */
#ifndef DOSER_PUMP_H
#define DOSER_PUMP_H

#include <stdbool.h>
#include <stdint.h>

#define PUMP_MAX_DOSE_X10    500u   /**< largest single dose, 0.1 ml */
#define PUMP_TRACE_SAMPLES   512u   /**< back-pressure samples kept for field service */

typedef struct {
    uint32_t steps_per_ml;   /**< calibration, measured with a burette at commissioning */
    uint32_t total_x10;      /**< volume delivered since boot, 0.1 ml */
    uint32_t doses;          /**< successful doses since boot */
    int16_t  peak_pressure;  /**< highest back-pressure sample since boot, kPa */
} pump_status_t;

/** Reset the pump state and set the calibration. */
void pump_init(uint32_t steps_per_ml);

/**
 * Deliver one dose.
 * @param time_s      timestamp for the event log
 * @param volume_x10  volume in 0.1 ml, 1..PUMP_MAX_DOSE_X10
 * @param tag         batch tag for the event log
 * @return motor steps issued, 0 when the request was refused
 */
uint32_t pump_dose(uint32_t time_s, uint16_t volume_x10, const char *tag);

/** Mean of the back-pressure samples held in the trace, kPa (0 when empty). */
uint32_t pump_mean_pressure(void);

/** Current state. */
const pump_status_t *pump_status(void);

#endif /* DOSER_PUMP_H */

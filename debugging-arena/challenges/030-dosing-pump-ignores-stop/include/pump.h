/** @file pump.h
 *  Peristaltic dosing pump: a stepper motor, a STOP button and a tubing occlusion sensor.
 *
 *  The pump_isr_* functions are called from interrupt handlers. Everything else is called
 *  from the main loop only.
 */
#ifndef PUMP_H
#define PUMP_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint32_t steps;                 /**< motor steps issued since pump_init() */
    uint32_t stops_handled;         /**< STOP presses acted on */
    uint32_t occlusions_handled;    /**< occlusion alarms acted on */
    uint32_t doses_completed;
} pump_stats_t;

void pump_init(void);
/** Start a dose of @p steps motor steps. Ignored while a dose is running. */
void pump_start(uint32_t steps);
/** One pass of the main loop: act on pending requests, then advance the motor. */
void pump_poll(void);
bool pump_running(void);
const volatile pump_stats_t *pump_stats(void);

/** STOP button was pressed (debounced). */
void pump_isr_stop_button(void);
/** Pressure sensor reports a blocked tube. */
void pump_isr_occlusion(void);

#endif /* PUMP_H */

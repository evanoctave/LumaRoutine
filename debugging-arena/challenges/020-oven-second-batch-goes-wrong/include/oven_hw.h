/**
 * @file oven_hw.h
 * @brief Board interface of the cure oven: element PWM, chamber thermocouple, door switch.
 *
 * On this bench build the board is simulated (sim/oven_hw.c): there is a small thermal model
 * behind these calls. The oven_sim_*() functions exist for the bench and the tests only.
 */
#ifndef OVEN_HW_H
#define OVEN_HW_H

#include <stdbool.h>
#include <stdint.h>

/** Set the element duty in permille; values above 1000 are clamped. */
void oven_pwm_set(uint32_t permille);
uint32_t oven_pwm_get(void);

/** Chamber temperature in tenths of a degree Celsius. */
int32_t oven_temp_decic(void);

bool oven_door_closed(void);

/** Bench only: put the model at this temperature, door closed, element off. */
void oven_sim_reset(int32_t temp_decic);
/** Bench only: the door opens `ms` milliseconds from now. */
void oven_sim_open_door_in(uint32_t ms);

#endif /* OVEN_HW_H */

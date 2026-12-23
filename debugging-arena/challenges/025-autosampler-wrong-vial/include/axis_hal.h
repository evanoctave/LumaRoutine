/**
 * @file axis_hal.h
 * @brief What motion control needs from the hardware. Implemented by the board support code,
 *        by the bench model (src/demo.c) and by the tests.
 */
#ifndef AXIS_HAL_H
#define AXIS_HAL_H

#include <stdint.h>

#define AXIS_CAROUSEL 0u
#define AXIS_PROBE    1u
#define AXIS_COUNT    2u

/** Encoder position of @p axis in counts. */
int32_t hal_encoder_read(unsigned axis);

/** Drive the motor: +1 towards higher counts, -1 towards lower, 0 stop. */
void hal_motor_set(unsigned axis, int direction);

#endif /* AXIS_HAL_H */

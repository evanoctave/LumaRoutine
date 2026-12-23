/* Heating profile: PROFILE_POINTS setpoints in tenths of a degree Celsius, one per profile step.
 * The profile lives in RAM and is loaded by the host PC over the serial link. */
#ifndef PARAMS_H
#define PARAMS_H

#include <stdint.h>

#define PROFILE_POINTS     30
#define PROFILE_BLOCK_MAX  8      /**< most setpoints one write may carry */
#define SETPOINT_MAX       3000   /**< 300.0 degC, limit of the hot end */

typedef enum {
    PARAM_OK = 0,
    PARAM_ERR_RANGE,   /**< the block does not lie entirely inside the profile, or is empty */
    PARAM_ERR_VALUE    /**< a setpoint is below 0 or above SETPOINT_MAX */
} param_status_t;

/** Fill the profile with the built-in safe default. */
void params_init(void);

/**
 * Write count setpoints (1..PROFILE_BLOCK_MAX) starting at index offset.
 * A block that is refused changes nothing.
 */
param_status_t params_write_block(uint16_t offset, uint8_t count, const int16_t *values);

/** Setpoint at index; index at or beyond PROFILE_POINTS returns the last setpoint. */
int16_t params_get(uint16_t index);

#endif /* PARAMS_H */

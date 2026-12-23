/** @file motor.h
 *  Stepper coil drive (full step) on a GPIO port.
 */
#ifndef MOTOR_H
#define MOTOR_H

#include <stdint.h>

/** Energise the coils for phase @p phase (0..3). */
void motor_apply(uint32_t phase);
/** De-energise all coils. */
void motor_release(void);

#endif /* MOTOR_H */

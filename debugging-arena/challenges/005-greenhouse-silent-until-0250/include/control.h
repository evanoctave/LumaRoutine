/** @file control.h - one control tick over all rules. */
#ifndef CONTROL_H
#define CONTROL_H

#include "plan.h"

/** Apply every rule to the current sensor values. */
void control_step(plan_t *plan);

/** Drive an output, counting changes; does nothing when it is already in that state. */
void control_set(output_t *out, int on);

#endif /* CONTROL_H */

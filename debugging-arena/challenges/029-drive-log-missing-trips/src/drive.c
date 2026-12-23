#include "drive.h"

#define CURRENT_TRIP_MA   8000
#define CURRENT_CLEAR_MA  5000
#define TEMP_TRIP_C       90
#define TEMP_CLEAR_C      75
#define HEARTBEAT_MS      50u

void drive_step(drive_t *d, int32_t setpoint_rpm, int32_t load)
{
    int32_t error = setpoint_rpm - d->rpm;

    d->integrator += error / 8;
    if (d->integrator > 9000) { d->integrator = 9000; }
    if (d->integrator < -9000) { d->integrator = -9000; }

    int32_t milliamp = error * 2 + d->integrator / 2 + load;
    if (milliamp < 0) { milliamp = 0; }
    if (milliamp > 12000) { milliamp = 12000; }

    if (milliamp > CURRENT_TRIP_MA) {
        (void)faults_set(d->faults, FAULT_OVERCURRENT, true);
    } else if (milliamp < CURRENT_CLEAR_MA) {
        (void)faults_set(d->faults, FAULT_OVERCURRENT, false);
    }

    /* first-order motor model: a tripped drive coasts */
    int32_t torque = (faults_active(d->faults) != 0u) ? 0 : milliamp - load;
    d->rpm += torque / 64 - d->rpm / 128;

    (void)rec_sample(d->rec, (int16_t)d->rpm, (int16_t)milliamp);
}

void supervisor_poll(supervisor_t *s, uint32_t now_ms, int32_t temp_c, bool heartbeat)
{
    if (temp_c >= TEMP_TRIP_C) {
        (void)faults_set(s->faults, FAULT_OVERTEMP, true);
    } else if (temp_c <= TEMP_CLEAR_C) {
        (void)faults_set(s->faults, FAULT_OVERTEMP, false);
    }

    if (heartbeat) {
        s->last_heartbeat_ms = now_ms;
    }
    (void)faults_set(s->faults, FAULT_LINK_LOST, now_ms - s->last_heartbeat_ms > HEARTBEAT_MS);
}

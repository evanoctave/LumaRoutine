/** @file drive.h
 *  The two periodic jobs of the conveyor drive: the speed control loop and the slower
 *  supervisor that watches temperature and the fieldbus heartbeat.
 */
#ifndef DRIVE_H
#define DRIVE_H

#include "faults.h"
#include "recorder.h"

typedef struct {
    faults_t   *faults;
    recorder_t *rec;
    int32_t     rpm;
    int32_t     integrator;
} drive_t;

typedef struct {
    faults_t *faults;
    uint32_t  last_heartbeat_ms;
} supervisor_t;

/** One control period. @p load is the simulated load torque. */
void drive_step(drive_t *d, int32_t setpoint_rpm, int32_t load);
/** One supervisor period. */
void supervisor_poll(supervisor_t *s, uint32_t now_ms, int32_t temp_c, bool heartbeat);

#endif /* DRIVE_H */

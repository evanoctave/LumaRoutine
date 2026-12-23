/**
 * @file safety.h
 * @brief Line interlock: what the conveyor does when a belt motor reports a fault.
 */
#ifndef SAFETY_H
#define SAFETY_H

/** Register the interlock with the drive module. Call once after drive_init(). */
int safety_init(void);

/** Number of interlock trips since safety_init(). */
unsigned safety_trip_count(void);

#endif /* SAFETY_H */

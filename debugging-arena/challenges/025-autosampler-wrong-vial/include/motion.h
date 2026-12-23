/**
 * @file motion.h
 * @brief Point-to-point moves for the autosampler's two axes.
 *
 * A move succeeds when the encoder has stayed within MOTION_WINDOW counts of the target for
 * MOTION_SETTLE_TICKS; it fails if that has not happened after MOTION_DEADLINE_TICKS.
 * Every accepted move is reported to its callback exactly once. The callback may start the
 * next move.
 */
#ifndef MOTION_H
#define MOTION_H

#include <stdbool.h>
#include <stdint.h>

#include "axis_hal.h"

#define MOTION_WINDOW         4
#define MOTION_SETTLE_TICKS   40u
#define MOTION_DEADLINE_TICKS 600u

typedef enum { MOVE_OK, MOVE_TIMEOUT } move_status_t;

typedef void (*move_done_fn)(void *ctx, unsigned axis, move_status_t status);

/** Call after timer_init(). */
void motion_init(void);

/** @return false if the axis does not exist or is busy. */
bool motion_start(unsigned axis, int32_t target, move_done_fn done, void *ctx);

/** Read the encoders and drive the motors. Call once per tick, before timer_tick(). */
void motion_poll(void);

bool motion_busy(unsigned axis);

/** Move records currently allocated (0 when both axes are idle). */
unsigned motion_records_in_use(void);

#endif /* MOTION_H */

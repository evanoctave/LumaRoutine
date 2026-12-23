/** @file blink.h */
#ifndef BLINK_H
#define BLINK_H

#include "board.h"

/**
 * Blink the LED @p count times with equal on and off times.
 * @return 0; -EINVAL for an incomplete @p board; otherwise the first error from led_set, after
 *         one more attempt to leave the LED off.
 */
int blink_run(const struct board *board, unsigned count, unsigned half_period_ms);

#endif

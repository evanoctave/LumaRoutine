/** @file Portable blink timing: no hardware access, so it is unit tested on the host. */
#ifndef HEARTBEAT_H
#define HEARTBEAT_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint32_t period_ms;
    uint32_t last_ms;
    bool led_on;
} heartbeat_t;

void heartbeat_init(heartbeat_t *hb, uint32_t period_ms, uint32_t now_ms);

/**
 * Toggle @c led_on when at least one period has passed since the last toggle. Correct across
 * wrap-around of the millisecond counter. A late call toggles once and restarts the period.
 * @return true if it toggled.
 */
bool heartbeat_poll(heartbeat_t *hb, uint32_t now_ms);

#endif

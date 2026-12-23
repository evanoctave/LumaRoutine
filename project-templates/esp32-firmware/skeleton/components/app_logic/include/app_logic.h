/**
 * @file app_logic.h
 * @brief Application logic with no hardware or RTOS dependency.
 */
#ifndef APP_LOGIC_H
#define APP_LOGIC_H

#include <stdbool.h>
#include <stdint.h>

/** A periodic on/off pattern. Treat the fields as private. */
typedef struct {
    uint32_t period_ms;
    uint32_t on_ms;
    uint32_t start_ms; /**< Start of the current period. */
} heartbeat_t;

/**
 * @brief Start a pattern at @p now_ms.
 * @return false (and @p hb untouched) if @p hb is NULL, @p period_ms is 0 or
 *         @p on_ms exceeds @p period_ms.
 */
bool heartbeat_init(heartbeat_t *hb, uint32_t now_ms, uint32_t period_ms, uint32_t on_ms);

/**
 * @brief Whether the output should be on at @p now_ms.
 *
 * @p now_ms is a free-running millisecond counter that may wrap. The result stays correct
 * across the wrap provided calls are less than 2^32 ms (about 49.7 days) apart.
 */
bool heartbeat_is_on(heartbeat_t *hb, uint32_t now_ms);

#endif

/**
 * @file ex09_status.h
 * @brief Solution to exercise 9: module state behind an interface instead of globals.
 *
 * The header exposes operations, not storage. Nothing here lets another file take the
 * address of the state, write an invalid value into it, or depend on its representation.
 */
#ifndef EX09_STATUS_H
#define EX09_STATUS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define STATUS_MSG_MAX 32u

typedef enum { STATUS_OK = 0, STATUS_WARN = 1, STATUS_FAULT = 2 } status_level_t;

/** Return the module to its power-on state. Tests call this before every case. */
void status_reset(void);

/** Advance the uptime counter by one tick (called from the timer path). */
void status_tick(void);

/** Milliseconds since reset, assuming one tick per millisecond. */
uint32_t status_uptime_ms(void);

/**
 * Record an event. The level only ever escalates until status_reset(): a later WARN does
 * not hide an earlier FAULT. The message is copied (truncated to STATUS_MSG_MAX - 1).
 * @return false if @p level is not a valid status_level_t or @p message is NULL.
 */
bool status_report(status_level_t level, const char *message);

/** Worst level reported since reset. */
status_level_t status_level(void);

/**
 * Copy the message of the worst event into @p out (always terminated if capacity > 0).
 * The caller owns the copy, so it cannot change under the caller's feet.
 * @return number of characters copied, excluding the terminator.
 */
size_t status_message(char *out, size_t capacity);

#endif /* EX09_STATUS_H */

/**
 * @file sequence.h
 * @brief Count messages lost between a producer and a consumer. No kernel or hardware
 *        dependency, so it is unit tested on the host.
 */
#ifndef SEQUENCE_H
#define SEQUENCE_H

#include <stdbool.h>
#include <stdint.h>

/** Receiver state. Zero-initialise before first use. */
struct sequence_tracker {
    uint32_t next; /**< Sequence number expected next. */
    bool started;  /**< False until the first message arrives. */
};

/**
 * Record a received sequence number.
 *
 * @param tracker  State, not NULL.
 * @param received Number carried by the message. Numbers may wrap from UINT32_MAX to 0.
 * @return Count of numbers skipped since the previous call; 0 for the first message.
 *         Reordered or duplicated messages are not supported (a queue delivers in order).
 */
uint32_t sequence_update(struct sequence_tracker *tracker, uint32_t received);

#endif /* SEQUENCE_H */

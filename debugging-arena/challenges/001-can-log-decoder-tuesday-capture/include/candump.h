/**
 * @file candump.h
 * @brief Parser for the log format written by `candump -L` (can-utils).
 *
 * One frame per line:
 *
 *     (1764583200.104512) can0 180#12C0FFB05A
 *      ^ seconds.micros    ^    ^   ^ 0..8 data bytes, two hex digits each
 *                          |    identifier, hex (3 digits standard, 8 digits extended)
 *                          interface name
 */
#ifndef CANDUMP_H
#define CANDUMP_H

#include <stdint.h>

#define CAN_MAX_DLC 8u

/** One classic CAN data frame as recorded in the log. */
typedef struct {
    double   timestamp;            /**< seconds since the epoch, as logged */
    uint32_t id;                   /**< 11-bit or 29-bit identifier */
    uint8_t  dlc;                  /**< number of valid bytes in data[] (0..8) */
    uint8_t  data[CAN_MAX_DLC];
} can_frame_t;

/**
 * Parse one log line.
 *
 * @param line  NUL-terminated line, with or without the trailing newline.
 * @param out   Receives the frame on success.
 * @return 0 on success, -1 when the line is not a data frame in `candump -L` format
 *         (blank line, comment, remote frame, bad hex, more than 8 data bytes).
 */
int candump_parse_line(const char *line, can_frame_t *out);

#endif /* CANDUMP_H */

/**
 * @file proto.h
 * @brief Serial framing between the flashing tool on the PC and the loader on the device.
 *
 *     0xA5 | cmd | len | payload[len] | sum
 *
 * `sum` is the low byte of cmd + len + every payload byte.
 */
#ifndef PROTO_H
#define PROTO_H

#include <stddef.h>
#include <stdint.h>

#define PROTO_SOF         0xA5u
#define PROTO_MAX_PAYLOAD 132u

typedef struct {
    uint8_t cmd;
    uint8_t len;
    uint8_t payload[PROTO_MAX_PAYLOAD];
} frame_t;

/** Decode one complete frame. @return 0, or -1 when the bytes are not a valid frame. */
int proto_decode(const uint8_t *bytes, size_t count, frame_t *out);

/** Read a line of hex bytes ("A5 10 00 10"). @return the number of bytes, or -1. */
int proto_parse_hex(const char *line, uint8_t *bytes, size_t capacity);

#endif /* PROTO_H */

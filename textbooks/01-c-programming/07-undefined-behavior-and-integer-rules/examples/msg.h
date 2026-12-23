/**
 * @file msg.h
 * @brief A small length-prefixed message format (worked example).
 *
 *   offset 0      type      1 byte
 *   offset 1..2   length    payload length, little-endian
 *   offset 3..    payload   `length` bytes, at most MSG_MAX_PAYLOAD
 *   offset 3+len  checksum  low 8 bits of the sum of all preceding bytes
 */
#ifndef MSG_H
#define MSG_H

#include <stddef.h>
#include <stdint.h>

#define MSG_HEADER_SIZE 3u
#define MSG_OVERHEAD    4u /* header + checksum */
#define MSG_MAX_PAYLOAD 64u

typedef struct {
    uint8_t type;
    uint16_t len;
    uint8_t payload[MSG_MAX_PAYLOAD];
} msg_t;

typedef enum {
    MSG_OK = 0,
    MSG_ERR_SHORT,    /* fewer bytes available than the message needs */
    MSG_ERR_TOO_LONG, /* declared length exceeds MSG_MAX_PAYLOAD */
    MSG_ERR_CHECKSUM
} msg_status_t;

/** Parse one message from buf[0..avail). *out is written only on MSG_OK. */
msg_status_t msg_parse(const uint8_t *buf, size_t avail, msg_t *out);

/* Deliberately vulnerable versions, defined in msg_vuln.c. */
msg_status_t msg_parse_v1(const uint8_t *buf, size_t avail, msg_t *out);
msg_status_t msg_parse_v2(const uint8_t *buf, size_t avail, msg_t *out);

#endif /* MSG_H */

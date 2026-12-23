/**
 * @file frame.h
 * @brief Wire framing of the sensor uplink (see docs/uplink-protocol.md).
 *
 * On the wire a frame is delimited by FRAME_FLAG bytes. Between two flags every FRAME_FLAG
 * or FRAME_ESC byte of the frame body is sent as FRAME_ESC followed by the byte XOR
 * FRAME_ESC_XOR (the HDLC byte-stuffing scheme). The body, before stuffing, is
 *
 *     type : 1 byte      one of enum frame_type
 *     seq  : 1 byte      sender's frame counter, wraps
 *     len  : 2 bytes     payload length, big-endian, 0..65535
 *     payload : len bytes
 *     crc  : 2 bytes     CRC-16/CCITT-FALSE over type..payload, big-endian
 */
#ifndef HUB_FRAME_H
#define HUB_FRAME_H

#include <stddef.h>
#include <stdint.h>

#define FRAME_FLAG         0x7Eu
#define FRAME_ESC          0x7Du
#define FRAME_ESC_XOR      0x20u

#define FRAME_HEADER_BYTES 4u
#define FRAME_CRC_BYTES    2u
#define FRAME_MAX_PAYLOAD  65535u
/** Largest body (header + payload + CRC) before byte stuffing. */
#define FRAME_MAX_BODY     (FRAME_HEADER_BYTES + FRAME_MAX_PAYLOAD + FRAME_CRC_BYTES)
/** Largest number of bytes between two flags: every body byte stuffed. */
#define FRAME_MAX_RAW      (2u * FRAME_MAX_BODY)

enum frame_type {
    FRAME_READING = 1,   /**< one measurement */
    FRAME_STATUS  = 2,   /**< sensor health report */
    FRAME_HISTORY = 3,   /**< a chunk of stored measurements, uploaded after an outage */
    FRAME_PING    = 4    /**< keep-alive, empty payload */
};

typedef enum {
    FRAME_OK = 0,
    FRAME_ERR_SHORT,     /**< fewer bytes than a header and a CRC */
    FRAME_ERR_ESCAPE,    /**< FRAME_ESC not followed by a stuffed byte */
    FRAME_ERR_TYPE,      /**< unknown frame type */
    FRAME_ERR_LENGTH,    /**< length field disagrees with the bytes received */
    FRAME_ERR_CRC        /**< checksum mismatch */
} frame_status_t;

/**
 * Called by frame_decode() for every valid frame. @p payload is only valid during the call.
 */
typedef void (*frame_handler_fn)(void *ctx, uint8_t type, uint8_t seq, const uint8_t *payload,
                                 size_t len);

/** CRC-16/CCITT-FALSE (poly 0x1021, no reflection). Start with 0xFFFF; chain by passing the
 *  previous result as @p crc. */
uint16_t frame_crc16(const uint8_t *data, size_t len, uint16_t crc);

/**
 * Build one frame ready for the wire, including the opening and the closing flag.
 * @return number of bytes written to @p out, or 0 when @p len exceeds FRAME_MAX_PAYLOAD or
 *         the frame does not fit in @p cap bytes
 */
size_t frame_encode(uint8_t type, uint8_t seq, const uint8_t *payload, size_t len, uint8_t *out,
                    size_t cap);

/**
 * Decode the bytes found between two flags and hand the payload to @p handler.
 *
 * The byte stuffing is undone in place: @p raw is overwritten with the frame body, and the
 * payload pointer given to the handler points into it. Stack use is a small constant that
 * does not depend on the frame, so the function is safe on a connection worker's stack for
 * every frame length the protocol allows.
 *
 * @param raw      stuffed bytes, flags excluded; modified
 * @param raw_len  number of bytes at @p raw, at most FRAME_MAX_RAW
 * @return FRAME_OK when the handler was called, otherwise why the frame was dropped
 */
frame_status_t frame_decode(uint8_t *raw, size_t raw_len, frame_handler_fn handler, void *ctx);

/** Human-readable name of a status code (never NULL). */
const char *frame_status_str(frame_status_t st);

#endif /* HUB_FRAME_H */

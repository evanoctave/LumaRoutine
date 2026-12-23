/**
 * @file gw_frame.h
 * @brief Wire format of the frames the field nodes send to the telemetry gateway.
 *
 *   +------+------+-----+----------------+---------+
 *   | 0xA5 | link | len | payload[len]   | crc16   |
 *   +------+------+-----+----------------+---------+
 *     1      1      1     0..GW_MAX_PAYLOAD  2 (big-endian)
 *
 * The CRC is CRC-16/CCITT-FALSE (poly 0x1021, init 0xFFFF, no reflection, no final XOR)
 * computed over link, len and the payload.
 */
#ifndef GW_FRAME_H
#define GW_FRAME_H

#include <stddef.h>
#include <stdint.h>

#define GW_FRAME_SOF     0xA5u
#define GW_MAX_PAYLOAD   64u
#define GW_FRAME_OVERHEAD 5u                       /* sof + link + len + crc16 */
#define GW_MAX_FRAME     (GW_MAX_PAYLOAD + GW_FRAME_OVERHEAD)

typedef enum {
    GW_OK = 0,
    GW_ERR_FORMAT = -1,   /**< too short, bad start byte, bad length or bad link id */
    GW_ERR_CRC    = -2    /**< well-formed frame whose checksum does not match */
} gw_status_t;

typedef struct {
    uint8_t link;                      /**< 0 .. GW_MAX_LINKS-1 */
    uint8_t len;                       /**< payload length in bytes */
    uint8_t payload[GW_MAX_PAYLOAD];
} gw_frame_t;

/** CRC-16/CCITT-FALSE of @p n bytes. The check value for "123456789" is 0x29B1. */
uint16_t gw_crc16(const uint8_t *data, size_t n);

/**
 * Serialise a frame.
 * @return number of bytes written to @p out, or 0 when the arguments are invalid or
 *         @p cap is too small.
 */
size_t gw_frame_encode(uint8_t link, const uint8_t *payload, size_t len, uint8_t *out, size_t cap);

/**
 * Parse one frame from @p buf.
 * On GW_ERR_CRC the link id in @p out is still valid (it is needed for the error counters).
 */
gw_status_t gw_frame_decode(const uint8_t *buf, size_t n, gw_frame_t *out);

#endif /* GW_FRAME_H */

/* Serial protocol between the host PC tool and the controller.
 *
 *   u8 0xA5 | u8 command | u8 length | length payload bytes | u8 checksum
 *
 * checksum is the XOR of command, length and payload.
 *   0x01 PING          no payload
 *   0x02 WRITE_BLOCK   u16 offset (little endian), u8 count, count x i16 setpoints (LE)
 *   0x03 START         no payload: run the profile from its first point
 */
#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <stdint.h>

#define PROTO_SYNC          0xA5u
#define PROTO_PAYLOAD_MAX   32u

typedef enum {
    PROTO_PENDING = 0,   /**< frame not complete yet */
    PROTO_ACK,           /**< frame accepted and carried out */
    PROTO_NAK_CHECKSUM,
    PROTO_NAK_FORMAT,    /**< unknown command or wrong payload length */
    PROTO_NAK_RANGE,
    PROTO_NAK_VALUE
} proto_result_t;

/** Forget any partly received frame. */
void protocol_init(void);

/** Feed one received byte. */
proto_result_t protocol_feed(uint8_t byte);

#endif /* PROTOCOL_H */

/* protocol.c - frame reassembly and command dispatch. Format: include/protocol.h. */
#include "protocol.h"

#include "heater.h"
#include "params.h"

enum { CMD_PING = 0x01, CMD_WRITE_BLOCK = 0x02, CMD_START = 0x03 };
enum { WAIT_SYNC, WAIT_COMMAND, WAIT_LENGTH, WAIT_PAYLOAD, WAIT_CHECKSUM };

static struct {
    uint8_t state;
    uint8_t command;
    uint8_t length;
    uint8_t received;
    uint8_t checksum;
    uint8_t payload[PROTO_PAYLOAD_MAX];
} s_rx;

void protocol_init(void)
{
    s_rx.state = WAIT_SYNC;
}

static proto_result_t write_block(const uint8_t *p, uint8_t length)
{
    if (length < 3u) {
        return PROTO_NAK_FORMAT;
    }
    uint16_t offset = (uint16_t)(p[0] | (p[1] << 8));
    uint8_t  count = p[2];
    if (count > PROFILE_BLOCK_MAX || length != 3u + 2u * count) {
        return PROTO_NAK_FORMAT;
    }
    int16_t values[PROFILE_BLOCK_MAX];
    for (unsigned i = 0; i < count; i++) {
        values[i] = (int16_t)(p[3u + 2u * i] | (p[4u + 2u * i] << 8));
    }
    switch (params_write_block(offset, count, values)) {
    case PARAM_OK:        return PROTO_ACK;
    case PARAM_ERR_RANGE: return PROTO_NAK_RANGE;
    case PARAM_ERR_VALUE: return PROTO_NAK_VALUE;
    }
    return PROTO_NAK_FORMAT;
}

static proto_result_t execute(void)
{
    switch (s_rx.command) {
    case CMD_PING:
        return (s_rx.length == 0u) ? PROTO_ACK : PROTO_NAK_FORMAT;
    case CMD_WRITE_BLOCK:
        return write_block(s_rx.payload, s_rx.length);
    case CMD_START:
        if (s_rx.length != 0u) {
            return PROTO_NAK_FORMAT;
        }
        heater_start();
        return PROTO_ACK;
    default:
        return PROTO_NAK_FORMAT;
    }
}

proto_result_t protocol_feed(uint8_t byte)
{
    switch (s_rx.state) {
    case WAIT_SYNC:
        if (byte == PROTO_SYNC) {
            s_rx.state = WAIT_COMMAND;
        }
        break;
    case WAIT_COMMAND:
        s_rx.command = byte;
        s_rx.checksum = byte;
        s_rx.state = WAIT_LENGTH;
        break;
    case WAIT_LENGTH:
        if (byte > PROTO_PAYLOAD_MAX) {
            s_rx.state = WAIT_SYNC;
            return PROTO_NAK_FORMAT;
        }
        s_rx.length = byte;
        s_rx.received = 0;
        s_rx.checksum ^= byte;
        s_rx.state = (byte == 0u) ? WAIT_CHECKSUM : WAIT_PAYLOAD;
        break;
    case WAIT_PAYLOAD:
        s_rx.payload[s_rx.received++] = byte;
        s_rx.checksum ^= byte;
        if (s_rx.received == s_rx.length) {
            s_rx.state = WAIT_CHECKSUM;
        }
        break;
    case WAIT_CHECKSUM:
    default:
        s_rx.state = WAIT_SYNC;
        return (byte == s_rx.checksum) ? execute() : PROTO_NAK_CHECKSUM;
    }
    return PROTO_PENDING;
}

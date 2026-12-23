/* Sensor uplink framing: CRC, byte stuffing, encode, decode. */
#include "frame.h"

#include <stdbool.h>

uint16_t frame_crc16(const uint8_t *data, size_t len, uint16_t crc)
{
    for (size_t i = 0; i < len; i++) {
        crc ^= (uint16_t)((uint16_t)data[i] << 8);
        for (int bit = 0; bit < 8; bit++) {
            crc = (crc & 0x8000u) ? (uint16_t)((crc << 1) ^ 0x1021u) : (uint16_t)(crc << 1);
        }
    }
    return crc;
}

/* ------------------------------------------------------------------- encode */

struct out_buf {
    uint8_t *p;
    size_t   len, cap;
    bool     overflow;
};

static void put_raw(struct out_buf *o, uint8_t b)
{
    if (o->len < o->cap) {
        o->p[o->len++] = b;
    } else {
        o->overflow = true;
    }
}

static void put_stuffed(struct out_buf *o, uint8_t b)
{
    if (b == FRAME_FLAG || b == FRAME_ESC) {
        put_raw(o, FRAME_ESC);
        put_raw(o, (uint8_t)(b ^ FRAME_ESC_XOR));
    } else {
        put_raw(o, b);
    }
}

size_t frame_encode(uint8_t type, uint8_t seq, const uint8_t *payload, size_t len, uint8_t *out,
                    size_t cap)
{
    if (len > FRAME_MAX_PAYLOAD) {
        return 0;
    }
    const uint8_t header[FRAME_HEADER_BYTES] = { type, seq, (uint8_t)(len >> 8), (uint8_t)len };
    uint16_t crc = frame_crc16(header, sizeof header, 0xFFFFu);
    crc = frame_crc16(payload, len, crc);

    struct out_buf o = { out, 0, cap, false };
    put_raw(&o, FRAME_FLAG);
    for (size_t i = 0; i < sizeof header; i++) {
        put_stuffed(&o, header[i]);
    }
    for (size_t i = 0; i < len; i++) {
        put_stuffed(&o, payload[i]);
    }
    put_stuffed(&o, (uint8_t)(crc >> 8));
    put_stuffed(&o, (uint8_t)crc);
    put_raw(&o, FRAME_FLAG);
    return o.overflow ? 0 : o.len;
}

/* ------------------------------------------------------------------- decode */

/* Undo the byte stuffing of up to `want` body bytes.
 *   *consumed = stuffed bytes read from src, *produced = body bytes written to dst.
 * Stops early when src runs out. Returns false on a malformed escape sequence. */
static bool unstuff(const uint8_t *src, size_t src_len, uint8_t *dst, size_t want,
                    size_t *consumed, size_t *produced)
{
    size_t in = 0, out = 0;
    while (in < src_len && out < want) {
        uint8_t b = src[in++];
        if (b == FRAME_ESC) {
            if (in == src_len) {
                return false;                 /* escape byte is the last byte */
            }
            b = (uint8_t)(src[in++] ^ FRAME_ESC_XOR);
            if (b != FRAME_FLAG && b != FRAME_ESC) {
                return false;                 /* only these two are ever stuffed */
            }
        }
        dst[out++] = b;
    }
    *consumed = in;
    *produced = out;
    return true;
}

static bool type_is_known(uint8_t type)
{
    return type == FRAME_READING || type == FRAME_STATUS || type == FRAME_HISTORY ||
           type == FRAME_PING;
}

frame_status_t frame_decode(const uint8_t *raw, size_t raw_len, frame_handler_fn handler,
                            void *ctx)
{
    uint8_t header[FRAME_HEADER_BYTES];
    size_t  used = 0, got = 0;

    if (raw_len < FRAME_HEADER_BYTES + FRAME_CRC_BYTES) {
        return FRAME_ERR_SHORT;
    }
    if (!unstuff(raw, raw_len, header, sizeof header, &used, &got)) {
        return FRAME_ERR_ESCAPE;
    }
    if (got != sizeof header) {
        return FRAME_ERR_SHORT;
    }
    uint8_t type = header[0];
    uint8_t seq = header[1];
    size_t  len = ((size_t)header[2] << 8) | header[3];
    if (!type_is_known(type)) {
        return FRAME_ERR_TYPE;
    }

    /* The rest of the frame: payload followed by the CRC. */
    size_t  rest_len = len + FRAME_CRC_BYTES;
    uint8_t rest[rest_len];
    size_t  rest_used = 0;
    if (!unstuff(raw + used, raw_len - used, rest, rest_len, &rest_used, &got)) {
        return FRAME_ERR_ESCAPE;
    }
    if (got != rest_len || used + rest_used != raw_len) {
        return FRAME_ERR_LENGTH;              /* shorter or longer than the header says */
    }

    uint16_t crc = frame_crc16(header, sizeof header, 0xFFFFu);
    crc = frame_crc16(rest, len, crc);
    uint16_t sent = (uint16_t)(((uint16_t)rest[len] << 8) | rest[len + 1]);
    if (crc != sent) {
        return FRAME_ERR_CRC;
    }

    handler(ctx, type, seq, rest, len);
    return FRAME_OK;
}

const char *frame_status_str(frame_status_t st)
{
    switch (st) {
    case FRAME_OK:         return "ok";
    case FRAME_ERR_SHORT:  return "too short";
    case FRAME_ERR_ESCAPE: return "bad escape sequence";
    case FRAME_ERR_TYPE:   return "unknown type";
    case FRAME_ERR_LENGTH: return "length mismatch";
    case FRAME_ERR_CRC:    return "bad checksum";
    default:               return "unknown status";
    }
}

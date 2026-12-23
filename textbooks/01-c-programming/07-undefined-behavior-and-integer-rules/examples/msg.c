/* msg.c - the corrected parser. */
#include <string.h>

#include "msg.h"

msg_status_t msg_parse(const uint8_t *buf, size_t avail, msg_t *out)
{
    if (avail < MSG_OVERHEAD) {
        return MSG_ERR_SHORT;
    }

    /* Each byte is converted to the destination width before shifting. */
    size_t len = (size_t)buf[1] | (size_t)buf[2] << 8;

    /* 1. Limit the untrusted value first: every later sum is then small. */
    if (len > MSG_MAX_PAYLOAD) {
        return MSG_ERR_TOO_LONG;
    }
    /* 2. Compare against what is left. avail >= MSG_OVERHEAD, so the
     *    subtraction cannot wrap. */
    if (len > avail - MSG_OVERHEAD) {
        return MSG_ERR_SHORT;
    }

    uint8_t sum = 0;
    for (size_t i = 0; i < MSG_HEADER_SIZE + len; i++) {
        sum = (uint8_t)(sum + buf[i]); /* modulo 256, on purpose */
    }
    if (sum != buf[MSG_HEADER_SIZE + len]) {
        return MSG_ERR_CHECKSUM;
    }

    out->type = buf[0];
    out->len = (uint16_t)len; /* len <= 64: the narrowing is exact */
    memcpy(out->payload, buf + MSG_HEADER_SIZE, len);
    return MSG_OK;
}

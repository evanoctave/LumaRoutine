/*
 * msg_vuln.c - DELIBERATELY VULNERABLE. Linked only into msg_exploit.
 *
 * Do not copy. v1 has a signed length; v2 is the tempting one-word "fix".
 */
#include <string.h>

#include "msg.h"

msg_status_t msg_parse_v1(const uint8_t *buf, size_t avail, msg_t *out)
{
    if (avail < MSG_OVERHEAD) {
        return MSG_ERR_SHORT;
    }
    int16_t len = buf[1] | (buf[2] << 8);     /* BUG: 0xFFFF becomes -1 */
    if (len > (int)MSG_MAX_PAYLOAD) {         /* -1 is not greater than 64 */
        return MSG_ERR_TOO_LONG;
    }
    if (len + (int)MSG_OVERHEAD > (int)avail) {
        return MSG_ERR_SHORT;
    }
    out->type = buf[0];
    out->len = len;
    memcpy(out->payload, buf + MSG_HEADER_SIZE, len); /* -1 -> SIZE_MAX */
    return MSG_OK;                            /* (checksum omitted) */
}

msg_status_t msg_parse_v2(const uint8_t *buf, size_t avail, msg_t *out)
{
    if (avail < MSG_OVERHEAD) {
        return MSG_ERR_SHORT;
    }
    uint16_t len = buf[1] | (buf[2] << 8);
    uint16_t total = len + MSG_OVERHEAD;      /* BUG: truncated to 16 bits */
    if (total > avail) {
        return MSG_ERR_SHORT;
    }
    if (total > MSG_MAX_PAYLOAD + MSG_OVERHEAD) {
        return MSG_ERR_TOO_LONG;
    }
    out->type = buf[0];
    out->len = len;
    memcpy(out->payload, buf + MSG_HEADER_SIZE, len); /* len is not total - 4 */
    return MSG_OK;
}

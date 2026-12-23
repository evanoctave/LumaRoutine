#include "gw_frame.h"

#include <string.h>

#include "gw_stats.h"

uint16_t gw_crc16(const uint8_t *data, size_t n)
{
    uint16_t crc = 0xFFFFu;
    for (size_t i = 0; i < n; i++) {
        crc ^= (uint16_t)((uint16_t)data[i] << 8);
        for (int bit = 0; bit < 8; bit++) {
            if ((crc & 0x8000u) != 0u) {
                crc = (uint16_t)((uint16_t)(crc << 1) ^ 0x1021u);
            } else {
                crc = (uint16_t)(crc << 1);
            }
        }
    }
    return crc;
}

size_t gw_frame_encode(uint8_t link, const uint8_t *payload, size_t len, uint8_t *out, size_t cap)
{
    if (out == NULL || len > GW_MAX_PAYLOAD || (payload == NULL && len != 0u)) {
        return 0u;
    }
    size_t total = len + GW_FRAME_OVERHEAD;
    if (cap < total) {
        return 0u;
    }
    out[0] = GW_FRAME_SOF;
    out[1] = link;
    out[2] = (uint8_t)len;
    if (len != 0u) {
        memcpy(&out[3], payload, len);
    }
    uint16_t crc = gw_crc16(&out[1], len + 2u);
    out[3u + len] = (uint8_t)(crc >> 8);
    out[4u + len] = (uint8_t)(crc & 0xFFu);
    return total;
}

gw_status_t gw_frame_decode(const uint8_t *buf, size_t n, gw_frame_t *out)
{
    if (buf == NULL || out == NULL || n < GW_FRAME_OVERHEAD || buf[0] != GW_FRAME_SOF) {
        return GW_ERR_FORMAT;
    }
    uint8_t link = buf[1];
    size_t len = buf[2];
    if (link >= GW_MAX_LINKS || len > GW_MAX_PAYLOAD || n != len + GW_FRAME_OVERHEAD) {
        return GW_ERR_FORMAT;
    }
    out->link = link;
    out->len = (uint8_t)len;
    uint16_t wire = (uint16_t)(((uint16_t)buf[3u + len] << 8) | buf[4u + len]);
    if (gw_crc16(&buf[1], len + 2u) != wire) {
        return GW_ERR_CRC;
    }
    if (len != 0u) {
        memcpy(out->payload, &buf[3], len);
    }
    return GW_OK;
}

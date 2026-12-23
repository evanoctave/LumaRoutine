/**
 * @file fwi_make.h
 * @brief Writes "FWI1" image files, intact or with one chosen defect. Used by the archive
 *        generator and by the tests to produce input for the scanner; deliberately shares no
 *        code with the scanner (own CRC, plain stdio).
 *        READ-ONLY part of the challenge kit. Do not edit.
 */
#ifndef FWI_MAKE_H
#define FWI_MAKE_H

#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum fwi_defect {
    FWI_INTACT = 0,
    FWI_PAYLOAD_BIT_FLIP, /* one payload bit differs            -> bad payload CRC */
    FWI_HEADER_BIT_FLIP,  /* one header bit differs             -> bad header CRC  */
    FWI_WRONG_MAGIC,      /* starts with "FWX1"                 -> bad magic       */
    FWI_CUT_IN_HEADER,    /* only the first 10 bytes exist      -> truncated       */
    FWI_CUT_IN_PAYLOAD    /* the last 100 payload bytes missing -> bad length      */
};

static inline uint32_t fwi_crc32(const uint8_t *data, size_t len)
{
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; bit++) {
            crc = (crc & 1u) ? (0xEDB88320u ^ (crc >> 1)) : (crc >> 1);
        }
    }
    return ~crc;
}

static inline void fwi_put_le32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

/**
 * Write one image file.
 * @param seed        selects the (pseudo-random) payload contents
 * @param payload_len 200..16384 bytes
 * @return 0 on success, -1 if the file could not be written.
 */
static inline int fwi_write_file(const char *path, uint16_t hw_id, uint8_t major, uint8_t minor,
                                 uint32_t seed, uint32_t payload_len, enum fwi_defect defect)
{
    static uint8_t payload[16384];
    uint8_t header[24];
    uint32_t state = seed * 2654435761u + 1u;

    if (payload_len < 200 || payload_len > sizeof payload) {
        return -1;
    }
    for (uint32_t i = 0; i < payload_len; i++) {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        payload[i] = (uint8_t)state;
    }

    memcpy(header, defect == FWI_WRONG_MAGIC ? "FWX1" : "FWI1", 4);
    header[4] = (uint8_t)hw_id;
    header[5] = (uint8_t)(hw_id >> 8);
    header[6] = minor;
    header[7] = major;
    fwi_put_le32(header + 8, payload_len);
    fwi_put_le32(header + 12, fwi_crc32(payload, payload_len));
    fwi_put_le32(header + 16, 0x08008000u);
    fwi_put_le32(header + 20, fwi_crc32(header, 20));

    size_t header_bytes = sizeof header;
    size_t payload_bytes = payload_len;
    switch (defect) {
    case FWI_PAYLOAD_BIT_FLIP: payload[payload_len / 2] ^= 0x10u; break;
    case FWI_HEADER_BIT_FLIP: header[5] ^= 0x01u; break;
    case FWI_CUT_IN_HEADER: header_bytes = 10; payload_bytes = 0; break;
    case FWI_CUT_IN_PAYLOAD: payload_bytes -= 100; break;
    default: break;
    }

    FILE *out = fopen(path, "wb");
    if (out == NULL) {
        return -1;
    }
    int ok = fwrite(header, 1, header_bytes, out) == header_bytes &&
             fwrite(payload, 1, payload_bytes, out) == payload_bytes;
    if (fclose(out) != 0) {
        ok = 0;
    }
    return ok ? 0 : -1;
}

#endif /* FWI_MAKE_H */

/* Test support: build FWPK packages in memory. Used by the tests and by mksamples.c.
 * Part of the test kit - do not edit. */
#ifndef MKIMAGE_H
#define MKIMAGE_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "crc32.h"
#include "fwimage.h"

struct mk_segment {
    const char *name;
    uint32_t    load_addr;
    uint32_t    length;
    uint8_t     seed;       /* payload byte i is (uint8_t)(seed + 7 * i) */
};

static inline void mk_wr16(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

static inline void mk_wr32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static inline uint8_t mk_payload_byte(uint8_t seed, uint32_t i)
{
    return (uint8_t)(seed + 7u * i);
}

/* Recompute the header CRC after the header or the table has been edited on purpose. */
static inline void mk_seal_header(uint8_t *buf)
{
    size_t count = (size_t)(buf[6] | (buf[7] << 8));
    uint32_t crc = crc32_update(0, buf, 20);
    crc = crc32_update(crc, buf + FW_HEADER_SIZE, count * FW_ENTRY_SIZE);
    mk_wr32(buf + 20, crc);
}

/* Write a valid package into buf (capacity cap). Returns its length, or 0 if it does not fit. */
static inline size_t mk_image(uint8_t *buf, size_t cap, const struct mk_segment *segs, size_t count)
{
    size_t offset = FW_HEADER_SIZE + count * FW_ENTRY_SIZE;
    size_t total = offset;
    for (size_t i = 0; i < count; i++) {
        total += segs[i].length;
    }
    if (total > cap) {
        return 0;
    }
    memset(buf, 0, total);
    memcpy(buf, "FWPK", 4);
    mk_wr16(buf + 4, 1);
    mk_wr16(buf + 6, (uint32_t)count);
    mk_wr32(buf + 8, 0x00020403u);            /* firmware 2.4.3 */
    mk_wr32(buf + 12, 0x08004000u);
    mk_wr32(buf + 16, (uint32_t)total);
    for (size_t i = 0; i < count; i++) {
        uint8_t *entry = buf + FW_HEADER_SIZE + i * FW_ENTRY_SIZE;
        uint8_t *payload = buf + offset;
        for (uint32_t k = 0; k < segs[i].length; k++) {
            payload[k] = mk_payload_byte(segs[i].seed, k);
        }
        strncpy((char *)entry, segs[i].name, 8);
        mk_wr32(entry + 8, segs[i].load_addr);
        mk_wr32(entry + 12, (uint32_t)offset);
        mk_wr32(entry + 16, segs[i].length);
        mk_wr32(entry + 20, crc32_update(0, payload, segs[i].length));
        offset += segs[i].length;
    }
    mk_seal_header(buf);
    return total;
}

#endif /* MKIMAGE_H */

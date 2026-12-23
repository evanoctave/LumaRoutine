/** Byte-order independent load/store helpers.
 *
 * Each function moves one integer between a value and a byte array whose order
 * is fixed by the function name. Only values are shifted, never memory, so the
 * result does not depend on the host's byte order or on the pointer's
 * alignment. */
#ifndef WIRE_H
#define WIRE_H

#include <stdint.h>

static inline void put_be16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v >> 8);
    p[1] = (uint8_t)v;
}

static inline void put_be32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}

static inline uint16_t get_be16(const uint8_t *p)
{
    return (uint16_t)(((unsigned)p[0] << 8) | (unsigned)p[1]);
}

static inline uint32_t get_be32(const uint8_t *p)
{
    /* Cast BEFORE shifting: p[0] would otherwise promote to (signed) int. */
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) |
           (uint32_t)p[3];
}

static inline uint32_t get_le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

/** Two's-complement reinterpretation without an implementation-defined cast. */
static inline int16_t to_i16(uint16_t u)
{
    return (u <= INT16_MAX) ? (int16_t)u : (int16_t)((int32_t)u - 65536);
}

#endif

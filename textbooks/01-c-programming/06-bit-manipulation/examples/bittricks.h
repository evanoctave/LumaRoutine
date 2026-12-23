#ifndef BITTRICKS_H
#define BITTRICKS_H
/*
 * Portable 32-bit bit tricks. Every function is defined for every input,
 * including 0, which is where the compiler builtins are not.
 */
#include <stdbool.h>
#include <stdint.h>

static inline bool is_pow2(uint32_t x)
{
    return x != 0u && (x & (x - 1u)) == 0u;
}

/* `align` must be a power of two. align_up wraps to 0 near UINT32_MAX. */
static inline uint32_t align_down(uint32_t x, uint32_t align)
{
    return x & ~(align - 1u);
}

static inline uint32_t align_up(uint32_t x, uint32_t align)
{
    return (x + (align - 1u)) & ~(align - 1u);
}

/* Smallest power of two >= x; 1 for x == 0; 0 if it does not fit in 32 bits. */
static inline uint32_t round_up_pow2(uint32_t x)
{
    if (x <= 1u) {
        return 1u;
    }
    x -= 1u;          /* so that an exact power of two maps to itself */
    x |= x >> 1;      /* copy the highest set bit into every lower position */
    x |= x >> 2;
    x |= x >> 4;
    x |= x >> 8;
    x |= x >> 16;
    return x + 1u;    /* wraps to 0 when x was above 2^31 */
}

static inline uint32_t lowest_set(uint32_t x)        { return x & (0u - x); }
static inline uint32_t clear_lowest_set(uint32_t x)  { return x & (x - 1u); }

static inline unsigned popcount32(uint32_t x)
{
    x = x - ((x >> 1) & 0x55555555u);                  /* 16 two-bit counts */
    x = (x & 0x33333333u) + ((x >> 2) & 0x33333333u);  /* 8 four-bit counts */
    x = (x + (x >> 4)) & 0x0F0F0F0Fu;                  /* 4 byte counts     */
    return (unsigned)((x * 0x01010101u) >> 24);        /* sum in top byte   */
}

static inline unsigned ctz32(uint32_t x)   /* 32 when x == 0 */
{
    return x == 0u ? 32u : popcount32(lowest_set(x) - 1u);
}

static inline unsigned clz32(uint32_t x)   /* 32 when x == 0 */
{
    if (x == 0u) {
        return 32u;
    }
    unsigned n = 0u;
    for (unsigned step = 16u; step != 0u; step >>= 1) {
        if ((x >> (32u - step)) == 0u) {   /* top `step` bits are all zero */
            n += step;
            x <<= step;
        }
    }
    return n;
}

static inline unsigned parity32(uint32_t x)  /* 1 if an odd number of ones */
{
    x ^= x >> 16;
    x ^= x >> 8;
    x ^= x >> 4;
    x ^= x >> 2;
    x ^= x >> 1;
    return (unsigned)(x & 1u);
}

static inline uint32_t bswap32(uint32_t x)
{
    return (x >> 24) | ((x >> 8) & 0x0000FF00u) |
           ((x << 8) & 0x00FF0000u) | (x << 24);
}

static inline uint32_t bitrev32(uint32_t x)
{
    x = ((x >> 1) & 0x55555555u) | ((x & 0x55555555u) << 1);
    x = ((x >> 2) & 0x33333333u) | ((x & 0x33333333u) << 2);
    x = ((x >> 4) & 0x0F0F0F0Fu) | ((x & 0x0F0F0F0Fu) << 4);
    return bswap32(x);
}

static inline uint32_t rotl32(uint32_t x, unsigned n)
{
    n &= 31u;                                  /* never shift by 32 */
    return (x << n) | (x >> ((32u - n) & 31u));
}

static inline uint32_t rotr32(uint32_t x, unsigned n)
{
    return rotl32(x, 32u - (n & 31u));
}

static inline uint32_t gray_encode(uint32_t b) { return b ^ (b >> 1); }

static inline uint32_t gray_decode(uint32_t g)
{
    for (unsigned s = 16u; s != 0u; s >>= 1) {
        g ^= g >> s;                           /* prefix XOR from the top */
    }
    return g;
}

#endif

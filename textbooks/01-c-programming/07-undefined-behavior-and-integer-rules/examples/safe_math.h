/**
 * @file safe_math.h
 * @brief Overflow-checked and saturating integer helpers.
 *
 * The *_portable functions test the operands BEFORE the operation and need
 * nothing beyond C11. The others use the GCC/Clang __builtin_*_overflow
 * family, which computes the result as if with infinite precision and reports
 * whether it fits the destination.
 */
#ifndef SAFE_MATH_H
#define SAFE_MATH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

/** Store a + b in *out. Returns false, leaving *out untouched, on overflow. */
static inline bool add_i32_portable(int32_t a, int32_t b, int32_t *out)
{
    if ((b > 0 && a > INT32_MAX - b) || (b < 0 && a < INT32_MIN - b)) {
        return false;
    }
    *out = a + b;
    return true;
}

/** Store a * b in *out. Returns false, leaving *out untouched, on overflow. */
static inline bool mul_size_portable(size_t a, size_t b, size_t *out)
{
    if (b != 0 && a > SIZE_MAX / b) {
        return false;
    }
    *out = a * b;
    return true;
}

/** True when [offset, offset + len) lies inside a buffer of cap bytes. */
static inline bool range_fits(size_t offset, size_t len, size_t cap)
{
    return offset <= cap && len <= cap - offset;
}

/** Add two samples, clamping to the int16_t range instead of wrapping. */
static inline int16_t sat_add_i16(int16_t a, int16_t b)
{
    int32_t wide = (int32_t)a + (int32_t)b; /* cannot overflow int32_t */
    if (wide > INT16_MAX) {
        return INT16_MAX;
    }
    if (wide < INT16_MIN) {
        return INT16_MIN;
    }
    return (int16_t)wide;
}

/** Unsigned saturating add: wraparound is defined, so test after the fact. */
static inline uint32_t sat_add_u32(uint32_t a, uint32_t b)
{
    uint32_t sum = a + b;
    return sum < a ? UINT32_MAX : sum;
}

/**
 * Allocate header + count * elem bytes.
 * Returns NULL, without calling malloc, if the size does not fit in size_t.
 */
static inline void *alloc_flex(size_t header, size_t count, size_t elem)
{
    size_t body;
    size_t total;
    if (__builtin_mul_overflow(count, elem, &body) ||
        __builtin_add_overflow(header, body, &total)) {
        return NULL;
    }
    return malloc(total);
}

#endif /* SAFE_MATH_H */

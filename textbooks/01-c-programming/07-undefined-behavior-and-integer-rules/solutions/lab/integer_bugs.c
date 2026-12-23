/* Reference solution for the lab. Read it only after your own tests pass. */
#include <ctype.h>
#include <stdlib.h>

#include "integer_bugs.h"

uint32_t lab_area_u16(uint16_t width, uint16_t height)
{
    /* uint16_t promotes to int; convert one operand so the product is
     * computed in an unsigned type of at least 32 bits. */
    return (uint32_t)width * height;
}

int lab_midpoint(int lo, int hi)
{
    /* hi - lo may exceed INT_MAX but always fits in unsigned, and modular
     * unsigned subtraction yields exactly that distance. Half of it fits int. */
    unsigned distance = (unsigned)hi - (unsigned)lo;
    return lo + (int)(distance / 2u);
}

uint32_t lab_load_be32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 |
           (uint32_t)p[2] << 8 | (uint32_t)p[3];
}

size_t lab_trimmed_length(const char *s, size_t n)
{
    /* n is the length that remains; test n > 0 before looking at s[n - 1]. */
    while (n > 0 && isspace((unsigned char)s[n - 1])) {
        n--;
    }
    return n;
}

bool lab_deadline_passed(uint32_t now, uint32_t start, uint32_t timeout)
{
    /* Modular subtraction gives elapsed time even across the wrap. */
    return (uint32_t)(now - start) >= timeout;
}

bool lab_record_in_bounds(size_t buf_len, size_t header_len,
                          size_t record_size, size_t index)
{
    if (record_size == 0 || header_len > buf_len) {
        return false;
    }
    /* Number of whole records that fit; no multiplication needed. */
    return index < (buf_len - header_len) / record_size;
}

void *lab_alloc_records(size_t header_len, size_t count, size_t record_size)
{
    if (record_size != 0 && count > (SIZE_MAX - header_len) / record_size) {
        return NULL;
    }
    return malloc(header_len + count * record_size);
}

int32_t lab_sum_sat(const int32_t *v, size_t n)
{
    /* 65536 values of magnitude <= 2^31 sum to at most 2^47. */
    int64_t sum = 0;
    for (size_t i = 0; i < n; i++) {
        sum += v[i];
    }
    if (sum > INT32_MAX) {
        return INT32_MAX;
    }
    if (sum < INT32_MIN) {
        return INT32_MIN;
    }
    return (int32_t)sum;
}

void lab_histogram(const char *s, size_t n, uint32_t hist[256])
{
    for (size_t i = 0; i < n; i++) {
        hist[(unsigned char)s[i]]++;
    }
}

unsigned lab_ring_used(uint8_t head, uint8_t tail)
{
    /* head - tail is an int in [-255, 255]; reduce it modulo 256. */
    return (uint8_t)(head - tail);
}

bool lab_over_limit(int reading, unsigned limit)
{
    return reading >= 0 && (unsigned)reading > limit;
}

uint64_t lab_ticks_to_us(uint32_t ticks, uint32_t tick_hz)
{
    /* (2^32 - 1) * 10^6 < 2^52, so 64 bits hold the intermediate. */
    return (uint64_t)ticks * 1000000u / tick_hz;
}

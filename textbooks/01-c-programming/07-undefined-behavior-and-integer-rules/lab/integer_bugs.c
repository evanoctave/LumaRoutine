/*
 * integer_bugs.c - starter for the lab. Each function has at least one defect
 * against its contract in integer_bugs.h. TODO(lab): fix all of them.
 */
#include <ctype.h>
#include <stdlib.h>

#include "integer_bugs.h"

uint32_t lab_area_u16(uint16_t width, uint16_t height)
{
    return width * height;
}

int lab_midpoint(int lo, int hi)
{
    return (lo + hi) / 2;
}

uint32_t lab_load_be32(const uint8_t *p)
{
    return p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3];
}

size_t lab_trimmed_length(const char *s, size_t n)
{
    size_t i = n - 1;
    while (i > 0 && isspace((unsigned char)s[i])) {
        i--;
    }
    return i + 1;
}

bool lab_deadline_passed(uint32_t now, uint32_t start, uint32_t timeout)
{
    return now >= start + timeout;
}

bool lab_record_in_bounds(size_t buf_len, size_t header_len,
                          size_t record_size, size_t index)
{
    size_t end = header_len + (index + 1) * record_size;
    return record_size != 0 && end <= buf_len;
}

void *lab_alloc_records(size_t header_len, size_t count, size_t record_size)
{
    return malloc(header_len + count * record_size);
}

int32_t lab_sum_sat(const int32_t *v, size_t n)
{
    int32_t sum = 0;
    for (size_t i = 0; i < n; i++) {
        sum += v[i];
    }
    return sum;
}

void lab_histogram(const char *s, size_t n, uint32_t hist[256])
{
    for (size_t i = 0; i < n; i++) {
        hist[s[i]]++;
    }
}

unsigned lab_ring_used(uint8_t head, uint8_t tail)
{
    return head - tail;
}

bool lab_over_limit(int reading, unsigned limit)
{
    return reading > limit;
}

uint64_t lab_ticks_to_us(uint32_t ticks, uint32_t tick_hz)
{
    return ticks * 1000000u / tick_hz;
}

/*
 * stackgauge.c - reference solution for the tb-1-03 lab.
 *
 * Design notes are in NOTES.md. The two decisions that matter:
 *   1. sg_high_water() scans UP from the lowest address. Scanning down from the top stops
 *      at the first byte that still holds paint, and deep frames are full of bytes that
 *      were never written.
 *   2. Pointers are compared as uintptr_t. `sp` is a stack-pointer value that may lie
 *      outside the region, and relational operators on pointers into different objects are
 *      undefined behaviour.
 */
#include "stackgauge.h"

sg_status_t sg_init(sg_stack_t *s, uint8_t *lo, size_t size)
{
    if (s == NULL || lo == NULL || size < SG_MIN_SIZE) {
        return SG_ERR_ARG;
    }
    s->lo = lo;
    s->size = size;
    return SG_OK;
}

void sg_paint(const sg_stack_t *s, const uint8_t *sp)
{
    uintptr_t lo;
    uintptr_t at;
    size_t count;
    size_t i;

    if (s == NULL || sp == NULL) {
        return;
    }
    lo = (uintptr_t)s->lo;
    at = (uintptr_t)sp;
    if (at <= lo) {
        return; /* nothing is free */
    }
    count = (size_t)(at - lo);
    if (count > s->size) {
        count = s->size; /* sp above the top: the whole region is free, and no more */
    }
    for (i = 0; i < count; i++) {
        s->lo[i] = (uint8_t)SG_PAINT_BYTE;
    }
}

size_t sg_headroom(const sg_stack_t *s)
{
    size_t untouched = 0;

    if (s == NULL) {
        return 0;
    }
    while (untouched < s->size && s->lo[untouched] == SG_PAINT_BYTE) {
        untouched++;
    }
    return untouched;
}

size_t sg_high_water(const sg_stack_t *s)
{
    if (s == NULL) {
        return 0;
    }
    return s->size - sg_headroom(s);
}

sg_status_t sg_check(const sg_stack_t *s, size_t min_headroom)
{
    size_t headroom;

    if (s == NULL) {
        return SG_ERR_ARG;
    }
    headroom = sg_headroom(s);
    if (headroom == 0) {
        return SG_OVERFLOW;
    }
    return headroom < min_headroom ? SG_LOW : SG_OK;
}

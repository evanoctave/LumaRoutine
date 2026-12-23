#ifndef FIELDLIB_H
#define FIELDLIB_H

#include <stdbool.h>
#include <stdint.h>

/** A run of `width` bits whose least significant bit is bit `pos`. */
typedef struct {
    uint8_t pos;
    uint8_t width;
} bf_field;

/** True if 1 <= width and pos + width <= 32. */
bool bf_is_valid(bf_field f);

/** Mask of the `width` lowest bits; widths of 32 or more give all ones. */
uint32_t bf_low_mask(unsigned width);

/** In-place mask of the field, or 0 for an invalid field. */
uint32_t bf_mask(bf_field f);

/** Field value shifted down to bit 0, or 0 for an invalid field. */
uint32_t bf_get(uint32_t word, bf_field f);

/** Replace the field. Returns false, leaving *word alone, if it cannot. */
bool bf_set(uint32_t *word, bf_field f, uint32_t value);

#endif

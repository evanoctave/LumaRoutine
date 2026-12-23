#include "fieldlib.h"

bool bf_is_valid(bf_field f)
{
    /* The operands promote to int, so the sum cannot wrap. */
    return f.width >= 1u && f.pos + f.width <= 32;
}

uint32_t bf_low_mask(unsigned width)
{
    /* (1u << 32) would be undefined, so the full width is a special case. */
    return width >= 32u ? UINT32_MAX : (UINT32_C(1) << width) - 1u;
}

uint32_t bf_mask(bf_field f)
{
    return bf_is_valid(f) ? bf_low_mask(f.width) << f.pos : 0u;
}

uint32_t bf_get(uint32_t word, bf_field f)
{
    return bf_is_valid(f) ? (word >> f.pos) & bf_low_mask(f.width) : 0u;
}

bool bf_set(uint32_t *word, bf_field f, uint32_t value)
{
    if (!bf_is_valid(f) || value > bf_low_mask(f.width)) {
        return false;                       /* never truncate silently */
    }
    *word = (*word & ~bf_mask(f)) | (value << f.pos);   /* clear, then set */
    return true;
}

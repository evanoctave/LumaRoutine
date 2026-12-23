/**
 * @file regfield.h
 * @brief REFERENCE SOLUTION. Field and flag helpers for 32-bit registers.
 *
 * A field is described by its mask alone (non-zero, contiguous 1 bits). The position is
 * never computed as a shift count: the lowest set bit of the mask, as a number, is 2^pos, so
 * multiplying by it shifts left by pos and dividing by it shifts right by pos. Unsigned
 * multiplication wraps modulo 2^32 (defined behaviour), so nothing here can shift by >= 32.
 * With a constant mask the compiler turns both operations back into single shifts.
 */
#ifndef LAB403_REGFIELD_H
#define LAB403_REGFIELD_H

#include <stdbool.h>
#include <stdint.h>

#include "bus.h"

/** 2^pos of the lowest 1 bit of `mask` (0 when mask is 0): x & -x in unsigned arithmetic. */
static inline uint32_t field_lsb(uint32_t mask)
{
    return mask & (~mask + 1u);
}

static inline uint32_t field_prep(uint32_t mask, uint32_t value)
{
    return (value * field_lsb(mask)) & mask; /* mask == 0 gives 0 */
}

static inline uint32_t field_get(uint32_t regval, uint32_t mask)
{
    if (mask == 0u) {
        return 0u; /* avoid dividing by zero */
    }
    return (regval & mask) / field_lsb(mask);
}

static inline bool field_fits(uint32_t mask, uint32_t value)
{
    if (mask == 0u) {
        return false;
    }
    return value <= (mask / field_lsb(mask)); /* right-aligned mask == largest value */
}

static inline bool reg_field_write(volatile uint32_t *reg, uint32_t mask, uint32_t value)
{
    uint32_t regval;

    if (!field_fits(mask, value)) {
        return false; /* checked before the bus is touched */
    }
    regval = bus_read32(reg);
    bus_write32(reg, (regval & ~mask) | field_prep(mask, value));
    return true;
}

static inline void reg_flags_clear_w1c(volatile uint32_t *reg, uint32_t flags)
{
    bus_write32(reg, flags); /* the 0 bits of the written value change nothing */
}

static inline void reg_flags_clear_w0c(volatile uint32_t *reg, uint32_t flags, uint32_t all_flags)
{
    bus_write32(reg, all_flags & ~flags); /* 1 = keep, 0 = clear, reserved bits = 0 */
}

#endif /* LAB403_REGFIELD_H */

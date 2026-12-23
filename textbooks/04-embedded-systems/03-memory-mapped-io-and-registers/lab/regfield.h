/**
 * @file regfield.h
 * @brief Field and flag helpers for 32-bit registers.
 *
 * TODO(lab) Task 2: implement every function in this file. The stubs compile but do nothing.
 *
 * Rules that the tests enforce:
 *   - A field is described by its mask alone: a non-zero mask whose 1 bits are contiguous,
 *     for example 0x000000F0 or 0x80000000 or 0xFFFFFFFF. You must derive the position from
 *     the mask. No function may execute a shift by 32 or more (undefined behaviour in C).
 *   - A mask of 0 is a caller error: field_prep/field_get return 0, field_fits returns false.
 *   - Registers are touched ONLY through bus_read32()/bus_write32() from bus.h, and only as
 *     often as each function's contract says. The tests count the accesses.
 */
#ifndef LAB403_REGFIELD_H
#define LAB403_REGFIELD_H

#include <stdbool.h>
#include <stdint.h>

#include "bus.h"

/**
 * Move `value` into the position of the field `mask`. Bits of `value` that do not fit in
 * the field are discarded. Example: field_prep(0x000000F0, 0xA) == 0x000000A0.
 */
static inline uint32_t field_prep(uint32_t mask, uint32_t value)
{
    (void)mask;
    (void)value;
    return 0u; /* TODO(lab) */
}

/**
 * Extract the field `mask` from the register value `regval`, right-aligned.
 * Example: field_get(0x12345678, 0x00FF0000) == 0x34.
 */
static inline uint32_t field_get(uint32_t regval, uint32_t mask)
{
    (void)regval;
    (void)mask;
    return 0u; /* TODO(lab) */
}

/** true when `value` can be stored in the field `mask` without losing bits. */
static inline bool field_fits(uint32_t mask, uint32_t value)
{
    (void)mask;
    (void)value;
    return false; /* TODO(lab) */
}

/**
 * Replace one field of a register and leave every other bit as it was read.
 * Contract: if `value` does not fit (or mask is 0) return false and perform NO bus access;
 * otherwise exactly one read followed by exactly one write, and return true.
 */
static inline bool reg_field_write(volatile uint32_t *reg, uint32_t mask, uint32_t value)
{
    (void)reg;
    (void)mask;
    (void)value;
    return false; /* TODO(lab) */
}

/**
 * Clear flags in a register whose flags are rc_w1 (write 1 to clear, writing 0 has no
 * effect). Contract: exactly one write, NO read; flags not named in `flags` are untouched.
 */
static inline void reg_flags_clear_w1c(volatile uint32_t *reg, uint32_t flags)
{
    (void)reg;
    (void)flags; /* TODO(lab) */
}

/**
 * Clear flags in a register whose flags are rc_w0 (write 0 to clear, writing 1 has no
 * effect). `all_flags` is the mask of every rc_w0 flag in the register; every other bit of
 * the register is reserved and must be written as 0.
 * Contract: exactly one write, NO read; only flags that are in `all_flags` can be cleared.
 */
static inline void reg_flags_clear_w0c(volatile uint32_t *reg, uint32_t flags, uint32_t all_flags)
{
    (void)reg;
    (void)flags;
    (void)all_flags; /* TODO(lab) */
}

#endif /* LAB403_REGFIELD_H */

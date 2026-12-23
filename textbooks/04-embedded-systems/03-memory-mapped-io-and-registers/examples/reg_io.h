/**
 * @file reg_io.h
 * @brief A deliberately tiny register-access layer for 32-bit memory-mapped registers.
 *
 * Every access a driver makes goes through reg_read()/reg_write(). That single seam buys
 * two things:
 *   - on the target the functions inline to one load or one store, exactly what
 *     `USART2->SR` would compile to (check with `make -C qemu disasm`);
 *   - on the host, compiling with -DREG_IO_TRACE routes every access through
 *     reg_io_trace_read()/reg_io_trace_write() (see host/fake_bus.c), which can record the
 *     order of accesses and model access types (rc_w1, rc_w0, read-to-clear, clock gating).
 *
 * The pointer parameters are pointers TO volatile: the object accessed is volatile, so the
 * compiler must perform exactly the accesses written, in the order written.
 *
 * Licence: MIT (see repository LICENSE).
 */
#ifndef ENGOS_TB403_REG_IO_H
#define ENGOS_TB403_REG_IO_H

#include <stdint.h>

#ifdef REG_IO_TRACE
uint32_t reg_io_trace_read(const volatile uint32_t *reg);
void     reg_io_trace_write(volatile uint32_t *reg, uint32_t value);
#endif

/** Read a register: exactly one 32-bit bus read. */
static inline uint32_t reg_read(const volatile uint32_t *reg)
{
#ifdef REG_IO_TRACE
    return reg_io_trace_read(reg);
#else
    return *reg;
#endif
}

/** Write a register: exactly one 32-bit bus write, no read. */
static inline void reg_write(volatile uint32_t *reg, uint32_t value)
{
#ifdef REG_IO_TRACE
    reg_io_trace_write(reg, value);
#else
    *reg = value;
#endif
}

/**
 * Read-modify-write: new = (old & ~clear_mask) | set_mask. One read, then one write.
 *
 * NOT atomic: an interrupt between the read and the write that changes the same register is
 * overwritten. NOT safe on registers that contain rc_w1 flags: every flag that reads as 1 is
 * written back as 1 and therefore cleared.
 */
static inline void reg_modify(volatile uint32_t *reg, uint32_t clear_mask, uint32_t set_mask)
{
    reg_write(reg, (reg_read(reg) & ~clear_mask) | set_mask);
}

static inline void reg_set_bits(volatile uint32_t *reg, uint32_t bits)
{
    reg_modify(reg, 0u, bits);
}

static inline void reg_clear_bits(volatile uint32_t *reg, uint32_t bits)
{
    reg_modify(reg, bits, 0u);
}

/**
 * Clear rc_w0 flags ("write 0 to clear, writing 1 has no effect"): a single write with 0 in
 * the flags to clear and 1 everywhere else. `flags` is a uint32_t parameter on purpose: the
 * CMSIS masks are `unsigned long`, which is 64 bits wide on a 64-bit host, so `~MASK` at the
 * call site would not fit in 32 bits there. Inverting the parameter is always a 32-bit `~`.
 */
static inline void reg_clear_flags_w0(volatile uint32_t *reg, uint32_t flags)
{
    reg_write(reg, ~flags);
}

/** Clear rc_w1 flags ("write 1 to clear, writing 0 has no effect"): a single write. */
static inline void reg_clear_flags_w1(volatile uint32_t *reg, uint32_t flags)
{
    reg_write(reg, flags);
}

/* ---- field helpers built on the CMSIS naming scheme <REG>_<FIELD>_Pos / <REG>_<FIELD>_Msk ---- */

/** Extract a field from a register value: REG_FIELD_GET(USART_CR2_STOP, cr2) -> 0..3. */
#define REG_FIELD_GET(field, regval) \
    ((uint32_t)(((uint32_t)(regval) & (uint32_t)(field##_Msk)) >> (field##_Pos)))

/** Shift a run-time value into field position; bits that do not fit are masked off. */
#define REG_FIELD_PREP(field, value) \
    ((uint32_t)((((uint32_t)(value)) << (field##_Pos)) & (uint32_t)(field##_Msk)))

/**
 * Same as REG_FIELD_PREP for a compile-time constant, but refuses to compile when the
 * constant does not fit in the field. A _Static_assert is a declaration, not an expression,
 * so it is wrapped in a struct whose size is multiplied by zero.
 */
#define REG_FIELD_CONST(field, value)                                                      \
    ((uint32_t)(0u * sizeof(struct {                                                       \
         _Static_assert(((((uint32_t)(value)) << (field##_Pos)) >> (field##_Pos)) ==       \
                            (uint32_t)(value) &&                                           \
                        ((((uint32_t)(value)) << (field##_Pos)) &                          \
                         ~(uint32_t)(field##_Msk)) == 0u,                                  \
                        "constant does not fit in field " #field);                         \
         int unused_;                                                                      \
     })) + ((((uint32_t)(value)) << (field##_Pos)) & (uint32_t)(field##_Msk)))

#endif /* ENGOS_TB403_REG_IO_H */

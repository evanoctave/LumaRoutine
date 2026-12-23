/**
 * @file regsim.h
 * @brief GIVEN -- do not edit. Host-side register simulator used by the lab tests.
 *
 * It is a model of the access types in lab.md ("Register access types"), not of a real chip.
 * Bits of a described register that are in none of the masks are read-only or reserved:
 * a bus write does not change them. A register that was never described is fully rw.
 */
#ifndef LAB403_REGSIM_H
#define LAB403_REGSIM_H

#include <stddef.h>
#include <stdint.h>

struct regsim_access {
    uint32_t rw;    /**< bit takes the written value */
    uint32_t rc_w1; /**< writing 1 clears, writing 0 has no effect */
    uint32_t rc_w0; /**< writing 0 clears, writing 1 has no effect */
};

/** Forget every description, hook and recorded access. */
void regsim_reset(void);

/** Give a register its access types. */
void regsim_describe(const volatile uint32_t *reg, struct regsim_access access);

/** Hardware side: OR bits into a register / overwrite it. Not a bus access, not recorded. */
void regsim_hw_set(const volatile uint32_t *reg, uint32_t bits);
void regsim_hw_write(const volatile uint32_t *reg, uint32_t value);

/** Arrange for `hook` to run once, immediately after the next bus read of `reg` returns its
 *  value -- the moment at which hardware can change the register "behind the driver's back". */
void regsim_after_next_read(const volatile uint32_t *reg, void (*hook)(void));

/** Bus traffic counters. */
size_t   regsim_reads(const volatile uint32_t *reg);
size_t   regsim_writes(const volatile uint32_t *reg);
size_t   regsim_total_accesses(void);
/** Value of the most recent bus write to `reg` (0 if there was none). */
uint32_t regsim_last_write(const volatile uint32_t *reg);

#endif /* LAB403_REGSIM_H */

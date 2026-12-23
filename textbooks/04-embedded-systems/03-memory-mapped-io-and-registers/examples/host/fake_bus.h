/**
 * @file fake_bus.h
 * @brief HOST-ONLY model of a peripheral bus for unit tests. It is a MODEL: it implements the
 *        access types the way reference manuals define them, not any particular chip.
 *
 * With -DREG_IO_TRACE, reg_io.h routes every register access here. The model
 *   1. records each access (read/write, which register, which value) so a test can assert
 *      on the exact bus traffic a driver produces, and
 *   2. applies per-register access types, so that a plain struct in RAM behaves like
 *      hardware where it matters: rc_w1 and rc_w0 flags, set-only and toggle bits,
 *      read-to-clear bits, read-only bits, and a clock gate.
 *
 * A register that was never described with fb_describe() is treated as fully read/write.
 * Fixed-size static storage, no heap.
 */
#ifndef ENGOS_TB403_FAKE_BUS_H
#define ENGOS_TB403_FAKE_BUS_H

#include <stddef.h>
#include <stdint.h>

/** Which bits of a register have which access type. Bits in no mask are read-only or
 *  reserved: software writes do not change them. */
struct fb_access {
    uint32_t rw;     /**< rw:    bit takes the written value */
    uint32_t rc_w1;  /**< rc_w1: writing 1 clears, writing 0 has no effect */
    uint32_t rc_w0;  /**< rc_w0: writing 0 clears, writing 1 has no effect */
    uint32_t rs;     /**< rs:    writing 1 sets, writing 0 has no effect */
    uint32_t toggle; /**< t:     writing 1 inverts, writing 0 has no effect */
    uint32_t rc_r;   /**< rc_r:  reading the register clears the bit */
};

enum fb_kind { FB_READ = 0, FB_WRITE = 1 };

/** One recorded bus access. For a read, `value` is the value returned to the driver. */
struct fb_record {
    enum fb_kind kind;
    const volatile uint32_t *reg;
    uint32_t value;
};

/** Forget all descriptions, clock gates and recorded accesses. Call at the start of a test. */
void fb_reset(void);

/** Attach access types to one register. */
void fb_describe(const volatile uint32_t *reg, struct fb_access access);

/**
 * Model a bus clock gate: while (*enable_reg & enable_mask) == 0, writes to the `size` bytes
 * starting at `block` are ignored and reads return 0.
 */
void fb_clock_gate(const void *block, size_t size, const volatile uint32_t *enable_reg,
                   uint32_t enable_mask);

/** The "hardware side": change a register without a bus access and without recording. */
void fb_hw_set(volatile uint32_t *reg, uint32_t bits);

/** Recorded accesses, oldest first. */
size_t                  fb_count(void);
const struct fb_record *fb_at(size_t index);
void                    fb_clear_log(void);

/** Number of recorded reads / writes of one register. */
size_t fb_reads_of(const volatile uint32_t *reg);
size_t fb_writes_of(const volatile uint32_t *reg);

#endif /* ENGOS_TB403_FAKE_BUS_H */

#ifndef BITLAB_H
#define BITLAB_H
/*
 * Lab interface for tb-1-06-bit-manipulation. Do not change this file.
 * Every function must be defined (no undefined or implementation-defined
 * behaviour) for every argument the contract does not exclude.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* ---- Part A: utilities --------------------------------------------- */

/** Length of the longest run of consecutive 1 bits (0..32). */
unsigned bl_longest_run(uint32_t x);

/** Index of the most significant 1 bit, or -1 if x == 0. No builtins. */
int bl_highest_set(uint32_t x);

/** Exchange the two nibbles inside each of the four bytes. */
uint32_t bl_swap_nibbles(uint32_t x);

/** True if m is non-zero and all its 1 bits are adjacent. */
bool bl_is_contiguous_mask(uint32_t m);

/**
 * Interpret the low `width` bits of value (1..32) as two's complement.
 * Bits above `width` are ignored. Returns 0 for any other width.
 */
int32_t bl_sign_extend(uint32_t value, unsigned width);

/* ---- Part B: register-field packer --------------------------------- */

typedef struct {
    unsigned pos;     /* index of the field's least significant bit */
    unsigned width;   /* 1..32 */
    bool is_signed;   /* two's complement within `width` bits */
} bl_field;

typedef enum {
    BL_OK = 0,
    BL_ERR_ARG,       /* a required pointer is NULL while n > 0 */
    BL_ERR_LAYOUT,    /* width 0, field outside 32 bits, or overlap */
    BL_ERR_RANGE      /* a value does not fit its field */
} bl_status;

/** Validate a field table. n == 0 is a valid, empty layout. */
bl_status bl_layout_check(const bl_field *f, size_t n);

/**
 * Write values[i] into field f[i] of *word. Bits outside every field are
 * preserved. On any error *word is not modified at all. Checks happen in
 * the order: arguments, layout, range.
 */
bl_status bl_pack(const bl_field *f, size_t n, const int64_t *values,
                  uint32_t *word);

/** Read every field of word into values[i], sign-extending signed ones. */
bl_status bl_unpack(const bl_field *f, size_t n, uint32_t word,
                    int64_t *values);

/**
 * Compute the value to write back to a register that has write-1-to-clear
 * flags (positions in w1c_mask) alongside ordinary read/write bits.
 *   - ordinary bits in clear_mask are cleared, then set_bits is applied;
 *   - other ordinary bits keep their value from `current`;
 *   - a w1c bit is written as 1 only if the caller put it in set_bits.
 */
uint32_t bl_rmw_value(uint32_t current, uint32_t w1c_mask,
                      uint32_t clear_mask, uint32_t set_bits);

/* ---- Part C: MSB-first bit writer ---------------------------------- */

typedef struct {
    uint8_t *buf;
    size_t cap_bytes;
    size_t nbits;     /* bits written so far */
} bl_bitwriter;

/** Start writing at bit 7 of buf[0]. The buffer may hold old data. */
void bl_bw_init(bl_bitwriter *w, uint8_t *buf, size_t cap_bytes);

/**
 * Append the n low bits of value (1 <= n <= 32), most significant first.
 * Returns false and writes nothing if n is out of range, value does not
 * fit in n bits, or fewer than n bits of space remain.
 * After a successful call, unwritten bits of the last touched byte are 0.
 * Bytes past the last touched byte are never modified.
 */
bool bl_bw_put(bl_bitwriter *w, uint32_t value, unsigned n);

#endif

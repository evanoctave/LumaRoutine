/**
 * @file stackgauge.h
 * @brief Stack watermarking ("painting") for a full-descending stack region.
 *
 * A stack region is the half-open byte range [lo, lo + size). The stack pointer starts at
 * lo + size and moves towards lo as calls nest; a stack pointer value `sp` means that the
 * bytes [sp, lo + size) are in use and the bytes [lo, sp) are free.
 *
 * The technique: fill the free part with a known byte, let the program run, then count how
 * many bytes at the low end still hold that byte. No heap, no globals: every function
 * works only on the region it is given, so the module can be unit-tested on a plain array
 * and used unchanged on a microcontroller.
 *
 * This header is the contract. Do not change it; implement it in stackgauge.c.
 */
#ifndef STACKGAUGE_H
#define STACKGAUGE_H

#include <stddef.h>
#include <stdint.h>

/** Fill value for unused stack bytes. */
#define SG_PAINT_BYTE 0xA5u

/** Smallest region sg_init() accepts, in bytes. */
#define SG_MIN_SIZE 16u

typedef struct {
    uint8_t *lo; /**< lowest address of the region          */
    size_t size; /**< length of the region in bytes         */
} sg_stack_t;

typedef enum {
    SG_OK = 0,       /**< headroom is at least the requested margin                    */
    SG_LOW = 1,      /**< headroom is below the requested margin, but not zero         */
    SG_OVERFLOW = 2, /**< no painted byte is left: the stack reached or passed `lo`    */
    SG_ERR_ARG = -1  /**< invalid argument                                             */
} sg_status_t;

/**
 * Describe a region. Does not write to the region.
 * @return SG_OK, or SG_ERR_ARG if @p s or @p lo is NULL or @p size < SG_MIN_SIZE.
 *         On error *s is left untouched (when s is not NULL).
 */
sg_status_t sg_init(sg_stack_t *s, uint8_t *lo, size_t size);

/**
 * Paint the free part of the region, [lo, sp), with SG_PAINT_BYTE.
 * Bytes at or above @p sp belong to live frames and must not be modified.
 * @p sp below lo paints nothing; @p sp above lo + size is treated as lo + size.
 * NULL @p s or @p sp: no effect.
 */
void sg_paint(const sg_stack_t *s, const uint8_t *sp);

/**
 * Deepest use of the stack since it was painted, in bytes, measured from the top:
 * size minus the number of consecutive SG_PAINT_BYTE bytes found starting at lo.
 * A never-used, fully painted region gives 0; a region with no paint at lo gives size.
 * NULL @p s gives 0.
 */
size_t sg_high_water(const sg_stack_t *s);

/** Bytes never touched: size - sg_high_water(s). NULL @p s gives 0. */
size_t sg_headroom(const sg_stack_t *s);

/**
 * Classify the state of the region against a required safety margin.
 * @return SG_OVERFLOW if the headroom is 0, else SG_LOW if it is below @p min_headroom,
 *         else SG_OK. SG_ERR_ARG for NULL @p s.
 */
sg_status_t sg_check(const sg_stack_t *s, size_t min_headroom);

#endif /* STACKGAUGE_H */

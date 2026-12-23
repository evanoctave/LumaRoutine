/** @file convert.h
 *  Integer-only helpers that turn ADC codes into engineering units.
 */
#ifndef CONVERT_H
#define CONVERT_H

#include <stdbool.h>
#include <stdint.h>

/** Code to millivolts, rounded. raw < 2^bits, bits <= 16, vref_mv <= 65535. */
uint32_t counts_to_mv(uint32_t raw, uint32_t vref_mv, unsigned bits);

/** Supply voltage from a reading of the internal reference.
 *  @param cal   code the reference gave when the supply was @p cal_mv
 *  @param raw   code the reference gives now
 *  @return supply in millivolts, or 0 if @p raw is 0 */
uint32_t supply_mv_from_ref(uint16_t cal, uint16_t raw, uint32_t cal_mv);

/** Straight line through (x1,y1) and (x2,y2), evaluated at x, rounded to the
 *  nearest integer. x1 != x2. The result must fit in int32_t. */
int32_t two_point(int32_t x, int32_t x1, int32_t y1, int32_t x2, int32_t y2);

/** Sum 4^extra samples and shift right by extra (rounded): the result has
 *  `extra` more bits than the input samples. extra <= 8. */
uint32_t oversample_decimate(const uint16_t *samples, unsigned extra);

/** First-order low-pass y += (x - y) / 2^k. The state is kept scaled by 2^k
 *  so that small differences are not truncated away. |x| * 2^k must fit. */
typedef struct {
    int32_t acc;
    unsigned k;
    bool primed;
} iir1;

void iir1_init(iir1 *f, unsigned k);
int32_t iir1_step(iir1 *f, int32_t x);

#endif

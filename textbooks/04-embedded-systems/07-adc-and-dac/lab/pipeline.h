/** @file pipeline.h
 *  Fixed-point measurement chain for a simulated bidirectional current sensor.
 *  The requirements are in ../lab.md. Do not change this interface.
 */
#ifndef PIPELINE_H
#define PIPELINE_H

#include <stdbool.h>
#include <stdint.h>

#define PL_BLOCK 16u            /**< raw samples per measurement */
#define PL_VREF_CAL_MV 3300u    /**< supply when vrefint_cal was recorded */
#define PL_FILTER_SHIFT 3u      /**< IIR: y += (x - y) / 8 */
#define PL_TRIP_MA 6000         /**< alarm sets above this */
#define PL_CLEAR_MA 5500        /**< alarm clears below this */

/** Two calibration points: measured sensor microvolts and the true current. */
typedef struct {
    int32_t uv1, ma1;
    int32_t uv2, ma2;
} pl_cal;

typedef struct {
    uint16_t vrefint_cal; /**< 12-bit reference code at PL_VREF_CAL_MV */
    pl_cal cal;
    int32_t acc;          /**< filter state */
    bool primed;          /**< false until the first valid measurement */
    bool alarm;           /**< over-current flag */
} pl_state;

/** Trimmed mean of a block of 12-bit samples, in 14-bit units (0..16380). */
uint32_t pl_block_code14(const uint16_t s[PL_BLOCK]);
/** Supply in mV from a reference reading; 0 if @p vrefint_raw is 0. */
uint32_t pl_vdda_mv(uint16_t vrefint_cal, uint16_t vrefint_raw);
/** Sensor output relative to mid-supply, in microvolts. */
int32_t pl_sense_uv(uint32_t code14, uint32_t vdda_mv);
/** Apply the two-point calibration; result in milliamps. */
int32_t pl_current_ma(const pl_cal *cal, int32_t uv);
void pl_init(pl_state *s, uint16_t vrefint_cal, pl_cal cal);
/** Run one block through the whole chain; returns the filtered current. */
int32_t pl_process(pl_state *s, const uint16_t sense[PL_BLOCK],
                   uint16_t vrefint_raw);

#endif

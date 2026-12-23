/**
 * @file adc_scale.h
 * @brief Integer scaling helpers for a battery-voltage measurement (chapter 1.01 worked example).
 *
 * This header contains declarations only: it tells every translation unit that includes it
 * what exists. The single definition of each name lives in adc_scale.c.
 */
#ifndef ADC_SCALE_H
#define ADC_SCALE_H

#include <stdint.h> /* a header includes what it uses, so it can be included first anywhere */

/** Largest code a 12-bit converter can produce: 2^12 - 1. */
#define ADC_FULL_SCALE 4095u

/** Number of conversions performed since program start. Defined in adc_scale.c. */
extern uint32_t adc_conversions;

/**
 * @brief Convert a raw 12-bit ADC code to millivolts at the ADC pin.
 * @param counts  raw code; values above ADC_FULL_SCALE are treated as ADC_FULL_SCALE
 * @param vref_mv ADC reference voltage in millivolts, at most 1 000 000
 * @return counts * vref_mv / ADC_FULL_SCALE, rounded to the nearest millivolt
 */
uint32_t adc_counts_to_mv(uint16_t counts, uint32_t vref_mv);

/**
 * @brief Crude state of charge of one Li-ion cell: a straight line between "empty" and "full".
 * @param cell_mv cell voltage in millivolts
 * @return 0 at or below 3300 mV, 100 at or above 4200 mV, linear (truncated) in between
 */
uint8_t battery_percent(uint32_t cell_mv);

#endif /* ADC_SCALE_H */

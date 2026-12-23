/** @file thermistor.h
 *  NTC thermistor in the lower leg of a divider fed from the ADC reference:
 *  VDDA --[R_fixed]--+--[NTC]-- GND
 */
#ifndef THERMISTOR_H
#define THERMISTOR_H

#include <stdint.h>

#define NTC_LUT_LEN 65u /**< 64 segments */

/** NTC resistance from a code; code must be in 1 .. 2^bits - 1. */
double ntc_resistance(double code, unsigned bits, double r_fixed);
/** Beta equation, degrees Celsius. */
double ntc_beta_c(double r, double r25, double beta);
/** Steinhart-Hart equation, degrees Celsius. */
double ntc_steinhart_c(double r, double a, double b, double c);
/** Fill a table of millidegrees at 65 equally spaced codes (build-time job). */
void ntc_lut_build(int32_t lut[NTC_LUT_LEN], double r_fixed, double r25,
                   double beta);
/** Integer-only lookup with linear interpolation; 6 <= bits <= 16. */
int32_t ntc_lut_mc(const int32_t lut[NTC_LUT_LEN], uint32_t code,
                   unsigned bits);

#endif

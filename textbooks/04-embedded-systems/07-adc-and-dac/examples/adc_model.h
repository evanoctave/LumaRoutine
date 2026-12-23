/** @file adc_model.h
 *  Host model of an N-bit ADC. It is a teaching model, not a model of the
 *  STM32 converter: one noise source, a linear offset/gain error and one
 *  smooth non-linearity.
 */
#ifndef ADC_MODEL_H
#define ADC_MODEL_H

#include <stdint.h>

typedef struct {
    unsigned bits;        /**< resolution, 1..24 */
    double vref;          /**< full-scale voltage */
    double noise_rms_lsb; /**< Gaussian noise added before the quantiser */
    double offset_lsb;    /**< offset error */
    double gain;          /**< 1.0 = no gain error */
    double bow_lsb;       /**< peak integral non-linearity (half-sine shape) */
    uint64_t rng;         /**< private generator state, so runs repeat exactly */
} adc_model;

/** Initialise an ideal converter (no noise, no errors). */
void adc_model_init(adc_model *m, unsigned bits, double vref, uint64_t seed);
/** Voltage of one code step: vref / 2^bits. */
double adc_lsb(const adc_model *m);
/** Convert a voltage; the result is clamped to 0 .. 2^bits - 1. */
uint32_t adc_convert(adc_model *m, double volts);
/** Uniform deviate in (0,1); @p state must be non-zero. */
double adc_uniform(uint64_t *state);

#endif

/**
 * @file adc.h
 * @brief Single-conversion analog-to-digital converter interface.
 *
 * read_raw blocks for one conversion (microseconds on typical hardware). Use one context at a
 * time per converter: two contexts would race on the channel selection.
 */
#ifndef EOS_HAL_ADC_H
#define EOS_HAL_ADC_H

#include <stddef.h>
#include <stdint.h>

#include "eos/status.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Operations an implementation provides. */
typedef struct {
    /** Convert one channel, right aligned. EOS_ERR_RANGE: no such channel. */
    eos_status_t (*read_raw)(void *ctx, uint32_t channel, uint16_t *raw);
    /** Report the number of bits per result, 1..16. */
    eos_status_t (*resolution_bits)(void *ctx, uint8_t *bits);
    /** Report the reference voltage (full scale) in millivolts. */
    eos_status_t (*reference_mv)(void *ctx, uint32_t *mv);
} eos_hal_adc_ops_t;

/** A converter. */
typedef struct {
    const eos_hal_adc_ops_t *ops; /**< function table */
    void *ctx;                    /**< implementation state */
} eos_hal_adc_t;

/** One conversion; see ::eos_hal_adc_ops_t::read_raw. */
static inline eos_status_t eos_hal_adc_read_raw(const eos_hal_adc_t *adc, uint32_t channel,
                                                uint16_t *raw)
{
    if (adc == NULL || adc->ops == NULL || raw == NULL) {
        return EOS_ERR_ARG;
    }
    if (adc->ops->read_raw == NULL) {
        return EOS_ERR_UNSUPPORTED;
    }
    return adc->ops->read_raw(adc->ctx, channel, raw);
}

/** Bits per result. */
static inline eos_status_t eos_hal_adc_resolution_bits(const eos_hal_adc_t *adc, uint8_t *bits)
{
    if (adc == NULL || adc->ops == NULL || bits == NULL) {
        return EOS_ERR_ARG;
    }
    if (adc->ops->resolution_bits == NULL) {
        return EOS_ERR_UNSUPPORTED;
    }
    return adc->ops->resolution_bits(adc->ctx, bits);
}

/** Reference voltage in millivolts. */
static inline eos_status_t eos_hal_adc_reference_mv(const eos_hal_adc_t *adc, uint32_t *mv)
{
    if (adc == NULL || adc->ops == NULL || mv == NULL) {
        return EOS_ERR_ARG;
    }
    if (adc->ops->reference_mv == NULL) {
        return EOS_ERR_UNSUPPORTED;
    }
    return adc->ops->reference_mv(adc->ctx, mv);
}

/**
 * @brief Convert a raw result to millivolts: raw * ref / (2^bits - 1), rounded to nearest.
 *
 * The maximum code maps to the reference voltage. Some datasheets divide by 2^bits instead; the
 * two differ by less than one step. Pure function, O(1), ISR safe.
 * @return EOS_ERR_ARG for NULL or bits outside 1..16, EOS_ERR_RANGE if raw exceeds full scale.
 */
static inline eos_status_t eos_hal_adc_to_mv(uint16_t raw, uint8_t bits, uint32_t ref_mv,
                                             uint32_t *mv)
{
    if (mv == NULL || bits < 1u || bits > 16u) {
        return EOS_ERR_ARG;
    }
    uint32_t full = (UINT32_C(1) << bits) - 1u;
    if (raw > full) {
        return EOS_ERR_RANGE;
    }
    /* 64-bit intermediate: 65535 * a few thousand mV already overflows 32 bits. */
    *mv = (uint32_t)(((uint64_t)raw * ref_mv + full / 2u) / full);
    return EOS_OK;
}

#ifdef __cplusplus
}
#endif
#endif /* EOS_HAL_ADC_H */

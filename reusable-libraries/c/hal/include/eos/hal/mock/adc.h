/**
 * @file mock/adc.h
 * @brief Converter fed from programmable sample sequences.
 *
 * Host-side test double. Fixed-size storage inside the struct, no allocation, not thread safe.
 * The struct members are public so tests can inspect them; change them only through the calls.
 */
#ifndef EOS_HAL_MOCK_ADC_H
#define EOS_HAL_MOCK_ADC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "eos/hal/adc.h"

#ifdef __cplusplus
extern "C" {
#endif

#define EOS_HAL_MOCK_ADC_CHANNELS 16u /**< channels 0..15 exist */

/** Sample source of one channel. */
typedef struct {
    const uint16_t *samples; /**< caller-owned, NULL until programmed */
    size_t count;            /**< number of samples */
    size_t pos;              /**< next one */
    bool repeat;             /**< start over at the end; else hold the last */
} eos_hal_mock_adc_channel_t;

/** Mock converter. */
typedef struct {
    uint8_t bits;                                                   /**< resolution */
    uint32_t ref_mv;                                                /**< reference */
    eos_hal_mock_adc_channel_t channels[EOS_HAL_MOCK_ADC_CHANNELS]; /**< sources */
    size_t reads;                                                   /**< successful reads */
    eos_status_t fail;                                              /**< one-shot fault */
} eos_hal_mock_adc_t;

/** Reset. EOS_ERR_ARG for NULL, bits outside 1..16 or a zero reference. */
eos_status_t eos_hal_mock_adc_init(eos_hal_mock_adc_t *m, uint8_t bits, uint32_t ref_mv);
/** Handle to give to the code under test. */
eos_hal_adc_t eos_hal_mock_adc_iface(eos_hal_mock_adc_t *m);
/**
 * Program a channel; @p samples is not copied. Reading an unprogrammed channel through the
 * interface gives EOS_ERR_STATE. EOS_ERR_RANGE: bad channel or a sample above full scale.
 */
eos_status_t eos_hal_mock_adc_program(eos_hal_mock_adc_t *m, uint32_t channel,
                                      const uint16_t *samples, size_t count, bool repeat);
/** Make the next conversion fail with @p status (an error), consuming no sample. */
eos_status_t eos_hal_mock_adc_fail_next(eos_hal_mock_adc_t *m, eos_status_t status);

#ifdef __cplusplus
}
#endif
#endif /* EOS_HAL_MOCK_ADC_H */

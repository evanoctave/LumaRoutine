#include "eos/hal/mock/adc.h"

#include <string.h>

static eos_status_t op_read_raw(void *ctx, uint32_t channel, uint16_t *raw)
{
    eos_hal_mock_adc_t *m = ctx;
    if (channel >= EOS_HAL_MOCK_ADC_CHANNELS) {
        return EOS_ERR_RANGE;
    }
    if (m->fail != EOS_OK) {
        eos_status_t st = m->fail;
        m->fail = EOS_OK;
        return st;
    }
    eos_hal_mock_adc_channel_t *c = &m->channels[channel];
    if (c->samples == NULL) {
        return EOS_ERR_STATE;
    }
    *raw = c->samples[c->pos];
    if (c->pos + 1u < c->count) {
        c->pos++;
    } else if (c->repeat) {
        c->pos = 0u;
    }
    m->reads++;
    return EOS_OK;
}

static eos_status_t op_resolution(void *ctx, uint8_t *bits)
{
    *bits = ((const eos_hal_mock_adc_t *)ctx)->bits;
    return EOS_OK;
}

static eos_status_t op_reference(void *ctx, uint32_t *mv)
{
    *mv = ((const eos_hal_mock_adc_t *)ctx)->ref_mv;
    return EOS_OK;
}

static const eos_hal_adc_ops_t mock_ops = { op_read_raw, op_resolution, op_reference };

eos_status_t eos_hal_mock_adc_init(eos_hal_mock_adc_t *m, uint8_t bits, uint32_t ref_mv)
{
    if (m == NULL || bits < 1u || bits > 16u || ref_mv == 0u) {
        return EOS_ERR_ARG;
    }
    memset(m, 0, sizeof *m);
    m->bits = bits;
    m->ref_mv = ref_mv;
    m->fail = EOS_OK;
    return EOS_OK;
}

eos_hal_adc_t eos_hal_mock_adc_iface(eos_hal_mock_adc_t *m)
{
    eos_hal_adc_t h = { m != NULL ? &mock_ops : NULL, m };
    return h;
}

eos_status_t eos_hal_mock_adc_program(eos_hal_mock_adc_t *m, uint32_t channel,
                                      const uint16_t *samples, size_t count, bool repeat)
{
    if (m == NULL || samples == NULL || count == 0u) {
        return EOS_ERR_ARG;
    }
    if (channel >= EOS_HAL_MOCK_ADC_CHANNELS) {
        return EOS_ERR_RANGE;
    }
    uint32_t full = (UINT32_C(1) << m->bits) - 1u;
    for (size_t i = 0u; i < count; i++) {
        if (samples[i] > full) {
            return EOS_ERR_RANGE;
        }
    }
    eos_hal_mock_adc_channel_t *c = &m->channels[channel];
    c->samples = samples;
    c->count = count;
    c->pos = 0u;
    c->repeat = repeat;
    return EOS_OK;
}

eos_status_t eos_hal_mock_adc_fail_next(eos_hal_mock_adc_t *m, eos_status_t status)
{
    if (m == NULL || status >= EOS_OK) {
        return EOS_ERR_ARG;
    }
    m->fail = status;
    return EOS_OK;
}

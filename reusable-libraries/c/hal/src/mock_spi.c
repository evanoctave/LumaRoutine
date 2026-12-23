#include "eos/hal/mock/spi.h"

#include <string.h>

static eos_status_t op_configure(void *ctx, const eos_hal_spi_config_t *cfg)
{
    eos_hal_mock_spi_t *m = ctx;
    m->cfg = *cfg;
    m->configured = true;
    return EOS_OK;
}

static uint8_t next_miso(eos_hal_mock_spi_t *m, uint8_t mosi, size_t index)
{
    if (m->device != NULL) {
        return m->device(m->device_arg, mosi, index);
    }
    if (m->response_pos < m->response_len) {
        return m->responses[m->response_pos++];
    }
    return 0xFFu; /* an undriven MISO line with a pull-up */
}

static eos_status_t op_transfer(void *ctx, const uint8_t *tx, uint8_t *rx, size_t len)
{
    eos_hal_mock_spi_t *m = ctx;
    if (!m->configured) {
        return EOS_ERR_STATE;
    }
    if (len == 0u) {
        return EOS_OK;
    }
    if (m->fail != EOS_OK) {
        eos_status_t st = m->fail;
        m->fail = EOS_OK;
        return st;
    }
    /* A full log never changes what the code under test sees; it only stops recording. */
    bool record = m->record_count < EOS_HAL_MOCK_SPI_TRANSFERS &&
                  len <= EOS_HAL_MOCK_SPI_BYTES - m->bytes_used;
    for (size_t i = 0u; i < len; i++) {
        uint8_t out = tx != NULL ? tx[i] : (uint8_t)EOS_HAL_SPI_FILL;
        uint8_t in = next_miso(m, out, i);
        if (rx != NULL) {
            rx[i] = in;
        }
        if (record) {
            m->mosi[m->bytes_used + i] = out;
            m->miso[m->bytes_used + i] = in;
        }
    }
    if (record) {
        m->records[m->record_count].offset = m->bytes_used;
        m->records[m->record_count].len = len;
        m->record_count++;
        m->bytes_used += len;
    } else {
        m->records_dropped++;
    }
    return EOS_OK;
}

static const eos_hal_spi_ops_t mock_ops = { op_configure, op_transfer };

eos_status_t eos_hal_mock_spi_init(eos_hal_mock_spi_t *m)
{
    if (m == NULL) {
        return EOS_ERR_ARG;
    }
    memset(m, 0, sizeof *m);
    m->device = NULL;
    m->fail = EOS_OK;
    return EOS_OK;
}

eos_hal_spi_t eos_hal_mock_spi_iface(eos_hal_mock_spi_t *m)
{
    eos_hal_spi_t h = { m != NULL ? &mock_ops : NULL, m };
    return h;
}

eos_status_t eos_hal_mock_spi_respond(eos_hal_mock_spi_t *m, const uint8_t *data, size_t len)
{
    if (m == NULL || (data == NULL && len != 0u)) {
        return EOS_ERR_ARG;
    }
    if (len > EOS_HAL_MOCK_SPI_RESPONSES - m->response_len) {
        return EOS_ERR_FULL;
    }
    if (len != 0u) {
        memcpy(&m->responses[m->response_len], data, len);
        m->response_len += len;
    }
    return EOS_OK;
}

eos_status_t eos_hal_mock_spi_set_device(eos_hal_mock_spi_t *m, eos_hal_mock_spi_device_t device,
                                         void *arg)
{
    if (m == NULL) {
        return EOS_ERR_ARG;
    }
    m->device = device;
    m->device_arg = arg;
    return EOS_OK;
}

eos_status_t eos_hal_mock_spi_fail_next(eos_hal_mock_spi_t *m, eos_status_t status)
{
    if (m == NULL || status >= EOS_OK) {
        return EOS_ERR_ARG;
    }
    m->fail = status;
    return EOS_OK;
}

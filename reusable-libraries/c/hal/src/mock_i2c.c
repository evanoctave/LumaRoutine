#include "eos/hal/mock/i2c.h"

#include <string.h>

static eos_hal_mock_i2c_dev_t *find_device(const eos_hal_mock_i2c_t *m, uint8_t addr)
{
    for (size_t i = 0u; i < m->device_count; i++) {
        if (m->devices[i]->addr == addr) {
            return m->devices[i];
        }
    }
    return NULL;
}

/* Deliver written bytes to a device, honouring an armed data NACK. */
static eos_status_t write_phase(eos_hal_mock_i2c_t *m, eos_hal_mock_i2c_dev_t *dev,
                                const uint8_t *data, size_t len)
{
    size_t accepted = len;
    if (m->nack_armed) {
        m->nack_armed = false;
        if (m->nack_after < len) {
            accepted = m->nack_after;
        }
    }
    for (size_t i = 0u; i < accepted; i++) {
        if (i == 0u) {
            dev->pointer = data[0];
            continue;
        }
        uint8_t reg = dev->pointer++; /* uint8_t: wraps 255 -> 0 */
        dev->regs[reg] = data[i];
        if (dev->on_write != NULL) {
            dev->on_write(dev, reg, data[i]);
        }
    }
    return accepted == len ? EOS_OK : EOS_HAL_I2C_ERR_DATA_NACK;
}

/* The whole transaction; rlen == 0 means no read phase, has_write false means no write phase. */
static eos_status_t run(eos_hal_mock_i2c_t *m, uint8_t addr, bool has_write,
                        const uint8_t *wdata, size_t wlen, uint8_t *rdata, size_t rlen)
{
    if (m->stuck) {
        return EOS_HAL_I2C_ERR_TIMEOUT;
    }
    if (m->fail != EOS_OK) {
        eos_status_t st = m->fail;
        m->fail = EOS_OK;
        return st;
    }
    eos_hal_mock_i2c_dev_t *dev = find_device(m, addr);
    if (dev == NULL) {
        return EOS_HAL_I2C_ERR_ADDR_NACK;
    }
    if (has_write) {
        eos_status_t st = write_phase(m, dev, wdata, wlen);
        if (st != EOS_OK) {
            return st;
        }
    }
    for (size_t i = 0u; i < rlen; i++) {
        rdata[i] = dev->regs[dev->pointer++];
    }
    return EOS_OK;
}

static eos_status_t record(eos_hal_mock_i2c_t *m, eos_hal_mock_i2c_kind_t kind, uint8_t addr,
                           size_t wlen, size_t rlen, eos_status_t status)
{
    if (m->log_count < EOS_HAL_MOCK_I2C_LOG) {
        eos_hal_mock_i2c_record_t *r = &m->log[m->log_count++];
        r->kind = kind;
        r->addr = addr;
        r->wlen = wlen;
        r->rlen = rlen;
        r->status = status;
    } else {
        m->log_dropped++;
    }
    return status;
}

static eos_status_t op_write(void *ctx, uint8_t addr, const uint8_t *data, size_t len)
{
    eos_status_t st = run(ctx, addr, true, data, len, NULL, 0u);
    return record(ctx, EOS_HAL_MOCK_I2C_WRITE, addr, len, 0u, st);
}

static eos_status_t op_read(void *ctx, uint8_t addr, uint8_t *data, size_t len)
{
    eos_status_t st = run(ctx, addr, false, NULL, 0u, data, len);
    return record(ctx, EOS_HAL_MOCK_I2C_READ, addr, 0u, len, st);
}

static eos_status_t op_write_read(void *ctx, uint8_t addr, const uint8_t *wdata, size_t wlen,
                                  uint8_t *rdata, size_t rlen)
{
    eos_status_t st = run(ctx, addr, true, wdata, wlen, rdata, rlen);
    return record(ctx, EOS_HAL_MOCK_I2C_WRITE_READ, addr, wlen, rlen, st);
}

static const eos_hal_i2c_ops_t mock_ops = { op_write, op_read, op_write_read };

eos_status_t eos_hal_mock_i2c_dev_init(eos_hal_mock_i2c_dev_t *dev, uint8_t addr)
{
    if (dev == NULL || addr > EOS_HAL_I2C_ADDR_MAX) {
        return EOS_ERR_ARG;
    }
    memset(dev, 0, sizeof *dev);
    dev->addr = addr;
    dev->on_write = NULL;
    return EOS_OK;
}

eos_status_t eos_hal_mock_i2c_init(eos_hal_mock_i2c_t *m)
{
    if (m == NULL) {
        return EOS_ERR_ARG;
    }
    memset(m, 0, sizeof *m);
    m->fail = EOS_OK;
    return EOS_OK;
}

eos_hal_i2c_t eos_hal_mock_i2c_iface(eos_hal_mock_i2c_t *m)
{
    eos_hal_i2c_t h = { m != NULL ? &mock_ops : NULL, m };
    return h;
}

eos_status_t eos_hal_mock_i2c_attach(eos_hal_mock_i2c_t *m, eos_hal_mock_i2c_dev_t *dev)
{
    if (m == NULL || dev == NULL) {
        return EOS_ERR_ARG;
    }
    if (find_device(m, dev->addr) != NULL) {
        return EOS_ERR_EXISTS;
    }
    if (m->device_count == EOS_HAL_MOCK_I2C_DEVICES) {
        return EOS_ERR_FULL;
    }
    m->devices[m->device_count++] = dev;
    return EOS_OK;
}

eos_status_t eos_hal_mock_i2c_nack_after(eos_hal_mock_i2c_t *m, size_t n)
{
    if (m == NULL) {
        return EOS_ERR_ARG;
    }
    m->nack_armed = true;
    m->nack_after = n;
    return EOS_OK;
}

eos_status_t eos_hal_mock_i2c_fail_next(eos_hal_mock_i2c_t *m, eos_status_t status)
{
    if (m == NULL || status >= EOS_OK) {
        return EOS_ERR_ARG;
    }
    m->fail = status;
    return EOS_OK;
}

eos_status_t eos_hal_mock_i2c_set_stuck(eos_hal_mock_i2c_t *m, bool stuck)
{
    if (m == NULL) {
        return EOS_ERR_ARG;
    }
    m->stuck = stuck;
    return EOS_OK;
}

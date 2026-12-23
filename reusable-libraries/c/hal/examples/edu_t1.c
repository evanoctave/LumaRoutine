#include "edu_t1.h"

static eos_status_t read_regs(const edu_t1_t *dev, uint8_t reg, uint8_t *out, size_t len)
{
    /* Repeated start: nobody can move the register pointer between the two halves. */
    return eos_hal_i2c_write_read(dev->bus, dev->addr, &reg, 1u, out, len);
}

eos_status_t edu_t1_init(edu_t1_t *dev, const eos_hal_i2c_t *bus, uint8_t addr)
{
    if (dev == NULL || bus == NULL || addr > EOS_HAL_I2C_ADDR_MAX) {
        return EOS_ERR_ARG;
    }
    dev->bus = bus;
    dev->addr = addr;
    dev->ready = false;

    uint8_t id = 0u;
    eos_status_t st = read_regs(dev, EDU_T1_REG_ID, &id, 1u);
    if (st != EOS_OK) {
        return st;
    }
    if (id != EDU_T1_ID) {
        return EOS_ERR_UNSUPPORTED;
    }
    dev->ready = true;
    return EOS_OK;
}

eos_status_t edu_t1_read_millicelsius(const edu_t1_t *dev, uint32_t max_polls, int32_t *out)
{
    if (dev == NULL || out == NULL || max_polls == 0u) {
        return EOS_ERR_ARG;
    }
    if (!dev->ready) {
        return EOS_ERR_STATE;
    }
    const uint8_t start[2] = { EDU_T1_REG_CTRL, EDU_T1_CTRL_START };
    eos_status_t st = eos_hal_i2c_write(dev->bus, dev->addr, start, sizeof start);
    if (st != EOS_OK) {
        return st;
    }
    for (uint32_t poll = 0u; poll < max_polls; poll++) {
        uint8_t status = 0u;
        st = read_regs(dev, EDU_T1_REG_STATUS, &status, 1u);
        if (st != EOS_OK) {
            return st;
        }
        if ((status & EDU_T1_STATUS_READY) == 0u) {
            continue;
        }
        uint8_t raw[2];
        st = read_regs(dev, EDU_T1_REG_TEMP, raw, sizeof raw);
        if (st != EOS_OK) {
            return st;
        }
        int32_t steps = (int32_t)(((uint32_t)raw[0] << 8) | raw[1]);
        if (steps >= 0x8000) {
            steps -= 0x10000; /* sign extend without implementation-defined casts */
        }
        *out = steps * 1000 / 16;
        return EOS_OK;
    }
    return EOS_ERR_TIMEOUT;
}

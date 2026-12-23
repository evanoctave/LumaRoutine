/**
 * @file i2c.h
 * @brief I2C controller (bus master) interface with 7-bit addressing.
 *
 * Every operation is one complete bus transaction ending in STOP (also after an error), is
 * blocking (O(length)), must not be called from an ISR, and needs one context at a time per bus.
 * Pins and clock rate are the implementation's initialisation job.
 *
 * Addresses are the 7-bit value, not shifted: a datasheet quoting "0x90/0x91" means 0x48.
 *
 * Failures are told apart so a driver can react to each (the EOS_HAL_I2C_ERR_* names are
 * aliases of eos_status_t codes):
 * - ADDR_NACK: nobody acknowledged the address (absent, unpowered or busy device);
 * - DATA_NACK: the device refused a written byte; earlier bytes may have taken effect;
 * - BUS: arbitration lost or an illegal START/STOP was seen;
 * - TIMEOUT: the bus stayed busy or a line stayed low too long (a stuck bus).
 * After any failure the contents of a read buffer are unspecified.
 */
#ifndef EOS_HAL_I2C_H
#define EOS_HAL_I2C_H

#include <stddef.h>
#include <stdint.h>

#include "eos/status.h"

#ifdef __cplusplus
extern "C" {
#endif

#define EOS_HAL_I2C_ERR_ADDR_NACK EOS_ERR_NOT_FOUND /**< address not acknowledged */
#define EOS_HAL_I2C_ERR_DATA_NACK EOS_ERR_CLOSED    /**< data byte not acknowledged */
#define EOS_HAL_I2C_ERR_BUS       EOS_ERR_IO        /**< bus protocol error */
#define EOS_HAL_I2C_ERR_TIMEOUT   EOS_ERR_TIMEOUT   /**< bus stuck / operation timed out */

/** Largest valid 7-bit address. */
#define EOS_HAL_I2C_ADDR_MAX 0x7Fu

/** Operations an implementation provides. */
typedef struct {
    /** START, address+W, @p len bytes, STOP. len 0 sends only the address (a presence probe). */
    eos_status_t (*write)(void *ctx, uint8_t addr, const uint8_t *data, size_t len);
    /** START, address+R, @p len (at least 1) bytes, STOP. */
    eos_status_t (*read)(void *ctx, uint8_t addr, uint8_t *data, size_t len);
    /**
     * Write then read with a repeated START and no STOP between them, so no other controller can
     * slip in between "select register" and "read it". Both lengths are at least 1.
     */
    eos_status_t (*write_read)(void *ctx, uint8_t addr, const uint8_t *wdata, size_t wlen,
                               uint8_t *rdata, size_t rlen);
} eos_hal_i2c_ops_t;

/** An I2C bus. */
typedef struct {
    const eos_hal_i2c_ops_t *ops; /**< function table */
    void *ctx;                    /**< implementation state */
} eos_hal_i2c_t;

/** Write transaction. EOS_ERR_ARG for NULL data with len > 0 or an address above 0x7F. */
static inline eos_status_t eos_hal_i2c_write(const eos_hal_i2c_t *i2c, uint8_t addr,
                                             const uint8_t *data, size_t len)
{
    if (i2c == NULL || i2c->ops == NULL || addr > EOS_HAL_I2C_ADDR_MAX ||
        (data == NULL && len != 0u)) {
        return EOS_ERR_ARG;
    }
    if (i2c->ops->write == NULL) {
        return EOS_ERR_UNSUPPORTED;
    }
    return i2c->ops->write(i2c->ctx, addr, data, len);
}

/** Read transaction. EOS_ERR_ARG for NULL data, len 0 or an address above 0x7F. */
static inline eos_status_t eos_hal_i2c_read(const eos_hal_i2c_t *i2c, uint8_t addr, uint8_t *data,
                                            size_t len)
{
    if (i2c == NULL || i2c->ops == NULL || addr > EOS_HAL_I2C_ADDR_MAX || data == NULL ||
        len == 0u) {
        return EOS_ERR_ARG;
    }
    if (i2c->ops->read == NULL) {
        return EOS_ERR_UNSUPPORTED;
    }
    return i2c->ops->read(i2c->ctx, addr, data, len);
}

/** Combined transaction. EOS_ERR_ARG for NULL buffers, zero lengths or an address above 0x7F. */
static inline eos_status_t eos_hal_i2c_write_read(const eos_hal_i2c_t *i2c, uint8_t addr,
                                                  const uint8_t *wdata, size_t wlen,
                                                  uint8_t *rdata, size_t rlen)
{
    if (i2c == NULL || i2c->ops == NULL || addr > EOS_HAL_I2C_ADDR_MAX || wdata == NULL ||
        wlen == 0u || rdata == NULL || rlen == 0u) {
        return EOS_ERR_ARG;
    }
    if (i2c->ops->write_read == NULL) {
        return EOS_ERR_UNSUPPORTED;
    }
    return i2c->ops->write_read(i2c->ctx, addr, wdata, wlen, rdata, rlen);
}

#ifdef __cplusplus
}
#endif
#endif /* EOS_HAL_I2C_H */

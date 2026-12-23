/**
 * @file mock/i2c.h
 * @brief Virtual I2C bus with register-map devices and fault injection.
 *
 * Host-side test double. Fixed-size storage inside the struct, no allocation, not thread safe.
 * The struct members are public so tests can inspect them; change them only through the calls.
 */
#ifndef EOS_HAL_MOCK_I2C_H
#define EOS_HAL_MOCK_I2C_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "eos/hal/i2c.h"

#ifdef __cplusplus
extern "C" {
#endif

#define EOS_HAL_MOCK_I2C_DEVICES 8u  /**< devices per bus */
#define EOS_HAL_MOCK_I2C_LOG     32u /**< transactions kept */

struct eos_hal_mock_i2c_dev;
/** Called after a register was written, so a simulated chip can react. */
typedef void (*eos_hal_mock_i2c_on_write_t)(struct eos_hal_mock_i2c_dev *dev, uint8_t reg,
                                            uint8_t value);

/**
 * A simulated device with 256 byte-wide registers. The first byte of a write selects a register;
 * further bytes are stored there and on, and reads continue from there. The pointer
 * auto-increments and wraps from 255 to 0.
 */
typedef struct eos_hal_mock_i2c_dev {
    uint8_t addr;                         /**< 7-bit address */
    uint8_t regs[256];                    /**< register file */
    uint8_t pointer;                      /**< current register */
    eos_hal_mock_i2c_on_write_t on_write; /**< optional hook */
    void *user;                           /**< for the hook */
} eos_hal_mock_i2c_dev_t;

/** Which interface call produced a log entry. */
typedef enum {
    EOS_HAL_MOCK_I2C_WRITE, EOS_HAL_MOCK_I2C_READ, EOS_HAL_MOCK_I2C_WRITE_READ
} eos_hal_mock_i2c_kind_t;

/** One transaction. */
typedef struct {
    eos_hal_mock_i2c_kind_t kind; /**< operation */
    uint8_t addr;                 /**< target */
    size_t wlen;                  /**< bytes asked to write */
    size_t rlen;                  /**< bytes asked to read */
    eos_status_t status;          /**< result */
} eos_hal_mock_i2c_record_t;

/** Mock bus. */
typedef struct {
    eos_hal_mock_i2c_dev_t *devices[EOS_HAL_MOCK_I2C_DEVICES]; /**< attached devices */
    size_t device_count;                                       /**< how many */
    eos_hal_mock_i2c_record_t log[EOS_HAL_MOCK_I2C_LOG];       /**< oldest first */
    size_t log_count;                                          /**< entries */
    size_t log_dropped;                                        /**< not recorded */
    bool stuck;                                                /**< a line is held low */
    eos_status_t fail;                                         /**< one-shot fault */
    bool nack_armed;                                           /**< data NACK pending */
    size_t nack_after;                                         /**< bytes accepted first */
} eos_hal_mock_i2c_t;

/** Reset a device: registers zero, no hook. EOS_ERR_ARG for NULL or an address above 0x7F. */
eos_status_t eos_hal_mock_i2c_dev_init(eos_hal_mock_i2c_dev_t *dev, uint8_t addr);
/** Reset a bus with no devices. */
eos_status_t eos_hal_mock_i2c_init(eos_hal_mock_i2c_t *m);
/** Handle to give to the code under test. */
eos_hal_i2c_t eos_hal_mock_i2c_iface(eos_hal_mock_i2c_t *m);
/** Attach a caller-owned device. EOS_ERR_EXISTS: address taken. EOS_ERR_FULL: no slot. */
eos_status_t eos_hal_mock_i2c_attach(eos_hal_mock_i2c_t *m, eos_hal_mock_i2c_dev_t *dev);
/**
 * One-shot: the next transaction that reaches its write phase has its first @p n bytes accepted
 * and byte n + 1 refused (DATA_NACK). The register-select byte counts. If it writes n bytes or
 * fewer, the fault is used up without effect.
 */
eos_status_t eos_hal_mock_i2c_nack_after(eos_hal_mock_i2c_t *m, size_t n);
/** One-shot: the next transaction returns @p status (an error) and moves no data. */
eos_status_t eos_hal_mock_i2c_fail_next(eos_hal_mock_i2c_t *m, eos_status_t status);
/** Hold a bus line low: every transaction times out until released. */
eos_status_t eos_hal_mock_i2c_set_stuck(eos_hal_mock_i2c_t *m, bool stuck);

#ifdef __cplusplus
}
#endif
#endif /* EOS_HAL_MOCK_I2C_H */

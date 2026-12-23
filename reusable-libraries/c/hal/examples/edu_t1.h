/**
 * @file edu_t1.h
 * @brief Driver for the "EDU-T1" I2C temperature sensor.
 *
 * THE EDU-T1 IS MADE UP. It exists to show the shape of a driver that depends only on
 * eos_hal_i2c_t; its registers match no real part and there is no datasheet but this comment.
 *
 * Registers (one byte each, pointer auto-increments):
 *   0x00 ID       reads EDU_T1_ID
 *   0x01 CTRL     write bit 0 = 1 to start one conversion (also clears STATUS)
 *   0x02 STATUS   bit 0 = result ready
 *   0x03 TEMP_H   result, two's complement, big endian, 1/16 degree Celsius per step
 *   0x04 TEMP_L
 */
#ifndef EDU_T1_H
#define EDU_T1_H

#include <stdbool.h>
#include <stdint.h>

#include "eos/hal/i2c.h"

#define EDU_T1_ADDR         0x48u /**< default address */
#define EDU_T1_ID           0x7Eu /**< identification value */
#define EDU_T1_REG_ID       0x00u /**< ID register */
#define EDU_T1_REG_CTRL     0x01u /**< control register */
#define EDU_T1_REG_STATUS   0x02u /**< status register */
#define EDU_T1_REG_TEMP     0x03u /**< first result register */
#define EDU_T1_CTRL_START   0x01u /**< start a conversion */
#define EDU_T1_STATUS_READY 0x01u /**< result ready */

/** Driver instance; initialise with ::edu_t1_init. */
typedef struct {
    const eos_hal_i2c_t *bus; /**< borrowed; must outlive the driver */
    uint8_t addr;             /**< device address */
    bool ready;               /**< identification succeeded */
} edu_t1_t;

/**
 * Probe the device and check its ID. Blocking; not for ISRs.
 * @return EOS_ERR_ARG, a bus error (EOS_HAL_I2C_ERR_*), or EOS_ERR_UNSUPPORTED if something
 *         else answers at that address.
 */
eos_status_t edu_t1_init(edu_t1_t *dev, const eos_hal_i2c_t *bus, uint8_t addr);

/**
 * Start a conversion, poll until ready and return millidegrees Celsius (truncated toward zero).
 * Blocking; O(max_polls) bus transactions. @p out is written only on EOS_OK.
 * @return EOS_ERR_ARG, EOS_ERR_STATE before a successful init, a bus error, or EOS_ERR_TIMEOUT
 *         if the device was not ready after @p max_polls status reads.
 */
eos_status_t edu_t1_read_millicelsius(const edu_t1_t *dev, uint32_t max_polls, int32_t *out);

#endif /* EDU_T1_H */

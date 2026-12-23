/**
 * @file mock/spi.h
 * @brief SPI transaction recorder with scripted responses or a simulated device.
 *
 * Host-side test double. Fixed-size storage inside the struct, no allocation, not thread safe.
 * The struct members are public so tests can inspect them; change them only through the calls.
 */
#ifndef EOS_HAL_MOCK_SPI_H
#define EOS_HAL_MOCK_SPI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "eos/hal/spi.h"

#ifdef __cplusplus
extern "C" {
#endif

#define EOS_HAL_MOCK_SPI_TRANSFERS 32u  /**< transactions kept */
#define EOS_HAL_MOCK_SPI_BYTES     512u /**< logged bytes per direction */
#define EOS_HAL_MOCK_SPI_RESPONSES 256u /**< scripted MISO bytes */

/**
 * Simulated device: return the MISO byte for this MOSI byte. @p index is the position inside the
 * current transfer (0 marks its start). Real hardware shifts both at once, so a faithful model
 * answers a command on the following byte, not the same one.
 */
typedef uint8_t (*eos_hal_mock_spi_device_t)(void *arg, uint8_t mosi, size_t index);

/** One recorded transfer; its bytes are mosi/miso[offset .. offset + len). */
typedef struct {
    size_t offset; /**< start in the byte logs */
    size_t len;    /**< length */
} eos_hal_mock_spi_record_t;

/** Mock SPI bus. */
typedef struct {
    bool configured;                                             /**< configure succeeded */
    eos_hal_spi_config_t cfg;                                    /**< last settings */
    eos_hal_mock_spi_record_t records[EOS_HAL_MOCK_SPI_TRANSFERS]; /**< transfers */
    size_t record_count;                                         /**< transfers recorded */
    size_t records_dropped;                                      /**< transfers not recorded */
    uint8_t mosi[EOS_HAL_MOCK_SPI_BYTES];                        /**< bytes sent */
    uint8_t miso[EOS_HAL_MOCK_SPI_BYTES];                        /**< bytes returned */
    size_t bytes_used;                                           /**< bytes in the logs */
    uint8_t responses[EOS_HAL_MOCK_SPI_RESPONSES];               /**< scripted MISO */
    size_t response_len;                                         /**< bytes scripted */
    size_t response_pos;                                         /**< bytes consumed */
    eos_hal_mock_spi_device_t device;                            /**< overrides the script */
    void *device_arg;                                            /**< its argument */
    eos_status_t fail;                                           /**< EOS_OK or one-shot fault */
} eos_hal_mock_spi_t;

/** Reset: unconfigured, empty logs, MISO idle (0xFF). */
eos_status_t eos_hal_mock_spi_init(eos_hal_mock_spi_t *m);
/** Handle to give to the code under test. */
eos_hal_spi_t eos_hal_mock_spi_iface(eos_hal_mock_spi_t *m);
/**
 * Append bytes the next transfers will read; 0xFF once used up. EOS_ERR_FULL (nothing added) if
 * they do not fit in the storage left since init.
 */
eos_status_t eos_hal_mock_spi_respond(eos_hal_mock_spi_t *m, const uint8_t *data, size_t len);
/** Attach (or with NULL detach) a simulated device. */
eos_status_t eos_hal_mock_spi_set_device(eos_hal_mock_spi_t *m, eos_hal_mock_spi_device_t device,
                                         void *arg);
/** Make the next transfer fail with @p status (must be an error) without moving data. */
eos_status_t eos_hal_mock_spi_fail_next(eos_hal_mock_spi_t *m, eos_status_t status);

#ifdef __cplusplus
}
#endif
#endif /* EOS_HAL_MOCK_SPI_H */

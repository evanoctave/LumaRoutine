/**
 * @file spi.h
 * @brief SPI controller (bus master) interface.
 *
 * Chip select is deliberately not part of it: drive it with a GPIO around the transfers, so that
 * several devices can share a bus and one selection can span several transfers.
 *
 * transfer is blocking (O(len)) and returns after the last bit has been clocked in. Not for ISR
 * use. One context at a time per bus.
 */
#ifndef EOS_HAL_SPI_H
#define EOS_HAL_SPI_H

#include <stddef.h>
#include <stdint.h>

#include "eos/status.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Byte sent for every position when the caller gives no transmit buffer (MOSI held high). */
#define EOS_HAL_SPI_FILL 0xFFu

/** Bit order on the wire. */
typedef enum { EOS_HAL_SPI_MSB_FIRST, EOS_HAL_SPI_LSB_FIRST } eos_hal_spi_order_t;

/** Bus settings. */
typedef struct {
    uint32_t max_hz;           /**< highest SCK the device tolerates; the port picks at or below */
    uint8_t mode;              /**< 0..3, equal to CPOL * 2 + CPHA */
    eos_hal_spi_order_t order; /**< bit order */
} eos_hal_spi_config_t;

/** Operations an implementation provides. */
typedef struct {
    /** Apply settings. EOS_ERR_RANGE if no SCK at or below max_hz is possible. */
    eos_status_t (*configure)(void *ctx, const eos_hal_spi_config_t *cfg);
    /**
     * Full duplex: clock out @p len bytes of @p tx while filling @p rx. tx NULL sends
     * EOS_HAL_SPI_FILL; rx NULL discards. len 0 is a no-op. EOS_ERR_STATE before configure,
     * EOS_ERR_IO on a controller fault, EOS_ERR_TIMEOUT if the controller never finishes.
     */
    eos_status_t (*transfer)(void *ctx, const uint8_t *tx, uint8_t *rx, size_t len);
} eos_hal_spi_ops_t;

/** An SPI bus. */
typedef struct {
    const eos_hal_spi_ops_t *ops; /**< function table */
    void *ctx;                    /**< implementation state */
} eos_hal_spi_t;

/** Configure the bus. EOS_ERR_ARG for NULL, max_hz 0, mode above 3 or a bad bit order. */
static inline eos_status_t eos_hal_spi_configure(const eos_hal_spi_t *spi,
                                                 const eos_hal_spi_config_t *cfg)
{
    if (spi == NULL || spi->ops == NULL || cfg == NULL || cfg->max_hz == 0u || cfg->mode > 3u ||
        (unsigned)cfg->order > (unsigned)EOS_HAL_SPI_LSB_FIRST) {
        return EOS_ERR_ARG;
    }
    if (spi->ops->configure == NULL) {
        return EOS_ERR_UNSUPPORTED;
    }
    return spi->ops->configure(spi->ctx, cfg);
}

/** Full-duplex transfer. EOS_ERR_ARG if len is non-zero and both buffers are NULL. */
static inline eos_status_t eos_hal_spi_transfer(const eos_hal_spi_t *spi, const uint8_t *tx,
                                                uint8_t *rx, size_t len)
{
    if (spi == NULL || spi->ops == NULL || (len != 0u && tx == NULL && rx == NULL)) {
        return EOS_ERR_ARG;
    }
    if (spi->ops->transfer == NULL) {
        return EOS_ERR_UNSUPPORTED;
    }
    return spi->ops->transfer(spi->ctx, tx, rx, len);
}

#ifdef __cplusplus
}
#endif
#endif /* EOS_HAL_SPI_H */

/**
 * @file mock/uart.h
 * @brief Serial port with RX injection, TX capture, loopback and explicit interrupt delivery.
 *
 * Host-side test double. Fixed-size storage inside the struct, no allocation, not thread safe.
 * The struct members are public so tests can inspect them; change them only through the calls.
 */
#ifndef EOS_HAL_MOCK_UART_H
#define EOS_HAL_MOCK_UART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "eos/hal/uart.h"

#ifdef __cplusplus
extern "C" {
#endif

#define EOS_HAL_MOCK_UART_RX 64u  /**< receive FIFO depth */
#define EOS_HAL_MOCK_UART_TX 256u /**< transmitted bytes captured */

/** Mock serial port. */
typedef struct {
    bool configured;                   /**< configure has succeeded */
    eos_hal_uart_config_t cfg;         /**< last configuration */
    uint8_t rx[EOS_HAL_MOCK_UART_RX];  /**< receive ring */
    size_t rx_head;                    /**< index of the oldest byte */
    size_t rx_count;                   /**< bytes waiting */
    uint8_t tx[EOS_HAL_MOCK_UART_TX];  /**< everything written, oldest first */
    size_t tx_len;                     /**< bytes captured */
    size_t tx_dropped;                 /**< bytes sent after the capture buffer filled */
    size_t tx_space;                   /**< bytes still accepted; SIZE_MAX means no limit */
    bool loopback;                     /**< TX is wired to RX */
    uint32_t errors;                   /**< pending error flags */
    uint32_t events;                   /**< enabled interrupt events */
    eos_hal_uart_handler_t handler;    /**< installed handler */
    void *handler_arg;                 /**< its argument */
} eos_hal_mock_uart_t;

/** Reset: unconfigured, empty, unlimited TX space, no loopback. */
eos_status_t eos_hal_mock_uart_init(eos_hal_mock_uart_t *m);
/** Handle to give to the code under test. */
eos_hal_uart_t eos_hal_mock_uart_iface(eos_hal_mock_uart_t *m);
/**
 * Bytes arriving on the RX line. Bytes that do not fit are lost, the overrun flag is set and
 * EOS_ERR_FULL returned, as on hardware. EOS_ERR_STATE before configure.
 */
eos_status_t eos_hal_mock_uart_inject(eos_hal_mock_uart_t *m, const uint8_t *data, size_t len);
/** Raise receive error flags (EOS_HAL_UART_ERROR_*). */
eos_status_t eos_hal_mock_uart_inject_error(eos_hal_mock_uart_t *m, uint32_t flags);
/** Connect or disconnect TX to RX. */
eos_status_t eos_hal_mock_uart_set_loopback(eos_hal_mock_uart_t *m, bool on);
/** Accept only @p space more bytes (0 = transmitter full); SIZE_MAX removes the limit. */
eos_status_t eos_hal_mock_uart_set_tx_space(eos_hal_mock_uart_t *m, size_t space);
/** Forget the captured TX bytes. */
eos_status_t eos_hal_mock_uart_clear_tx(eos_hal_mock_uart_t *m);
/**
 * Play the interrupt controller: call the handler while an enabled event is pending, at most
 * @p max_calls times (a handler that never clears its cause would otherwise loop for ever).
 * @return the number of calls made.
 */
size_t eos_hal_mock_uart_run_irqs(eos_hal_mock_uart_t *m, size_t max_calls);

#ifdef __cplusplus
}
#endif
#endif /* EOS_HAL_MOCK_UART_H */

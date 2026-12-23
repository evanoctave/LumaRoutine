/**
 * @file uart.h
 * @brief Asynchronous serial port interface with non-blocking I/O and interrupt control.
 *
 * Nothing here blocks: write accepts what the hardware can take now, read returns
 * EOS_ERR_AGAIN when nothing has arrived. Every operation except get/clear of errors requires a
 * successful configure first (EOS_ERR_STATE otherwise).
 *
 * Interrupts are level triggered: while an event is enabled and its condition holds, the handler
 * keeps being called. An RX handler must therefore read the data, and a TX-ready handler must
 * disable its own event once it has nothing left to send.
 *
 * Concurrency: one context may transmit while another receives. Two contexts using the same
 * direction need external locking.
 */
#ifndef EOS_HAL_UART_H
#define EOS_HAL_UART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "eos/status.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Interrupt events (bit mask). */
#define EOS_HAL_UART_EVENT_RX       (1u << 0) /**< at least one received byte is waiting */
#define EOS_HAL_UART_EVENT_TX_READY (1u << 1) /**< the transmitter can accept a byte */
#define EOS_HAL_UART_EVENT_ALL      (EOS_HAL_UART_EVENT_RX | EOS_HAL_UART_EVENT_TX_READY)

/** Sticky receive error flags (bit mask). */
#define EOS_HAL_UART_ERROR_OVERRUN (1u << 0) /**< a byte was lost because the buffer was full */
#define EOS_HAL_UART_ERROR_FRAMING (1u << 1) /**< stop bit not found */
#define EOS_HAL_UART_ERROR_PARITY  (1u << 2) /**< parity mismatch */
#define EOS_HAL_UART_ERROR_NOISE   (1u << 3) /**< line noise detected while sampling */

/** Parity setting. */
typedef enum {
    EOS_HAL_UART_PARITY_NONE, EOS_HAL_UART_PARITY_EVEN, EOS_HAL_UART_PARITY_ODD
} eos_hal_uart_parity_t;

/** Line format. */
typedef struct {
    uint32_t baud;                /**< bits per second, non-zero */
    uint8_t data_bits;            /**< 7 or 8 (parity bit not counted) */
    uint8_t stop_bits;            /**< 1 or 2 */
    eos_hal_uart_parity_t parity; /**< parity */
} eos_hal_uart_config_t;

/**
 * Interrupt handler. @p events holds the enabled events that are pending. Runs in interrupt
 * context on real hardware, so it must be short and must not block.
 */
typedef void (*eos_hal_uart_handler_t)(void *arg, uint32_t events);

/** Operations an implementation provides. */
typedef struct {
    /** Set the line format; disables both events and discards pending data. ISR: no. */
    eos_status_t (*configure)(void *ctx, const eos_hal_uart_config_t *cfg);
    /**
     * Queue up to @p len bytes without blocking and store the number taken in @p written.
     * EOS_OK if len is 0 or at least one byte was taken; EOS_ERR_AGAIN if none could be.
     * O(len). ISR: yes.
     */
    eos_status_t (*write)(void *ctx, const uint8_t *data, size_t len, size_t *written);
    /** Take one received byte, or EOS_ERR_AGAIN. Does not touch @p byte on failure. ISR: yes. */
    eos_status_t (*read_byte)(void *ctx, uint8_t *byte);
    /** Install (or with NULL remove) the interrupt handler. ISR: no. */
    eos_status_t (*set_handler)(void *ctx, eos_hal_uart_handler_t handler, void *arg);
    /** Enable or disable the events in @p events; others are unchanged. ISR: yes. */
    eos_status_t (*set_events)(void *ctx, uint32_t events, bool enable);
    /** Return the error flags accumulated since the last call, and clear them. ISR: yes. */
    eos_status_t (*take_errors)(void *ctx, uint32_t *flags);
} eos_hal_uart_ops_t;

/** A serial port. */
typedef struct {
    const eos_hal_uart_ops_t *ops; /**< function table */
    void *ctx;                     /**< implementation state */
} eos_hal_uart_t;

/** Configure the port. EOS_ERR_ARG for NULL or a format outside the documented values. */
static inline eos_status_t eos_hal_uart_configure(const eos_hal_uart_t *uart,
                                                  const eos_hal_uart_config_t *cfg)
{
    if (uart == NULL || uart->ops == NULL || cfg == NULL || cfg->baud == 0u ||
        cfg->data_bits < 7u || cfg->data_bits > 8u || cfg->stop_bits < 1u || cfg->stop_bits > 2u ||
        (unsigned)cfg->parity > (unsigned)EOS_HAL_UART_PARITY_ODD) {
        return EOS_ERR_ARG;
    }
    if (uart->ops->configure == NULL) {
        return EOS_ERR_UNSUPPORTED;
    }
    return uart->ops->configure(uart->ctx, cfg);
}

/** Non-blocking write; see ::eos_hal_uart_ops_t::write. @p data may be NULL only if len is 0. */
static inline eos_status_t eos_hal_uart_write(const eos_hal_uart_t *uart, const uint8_t *data,
                                              size_t len, size_t *written)
{
    if (written != NULL) {
        *written = 0u;
    }
    if (uart == NULL || uart->ops == NULL || written == NULL || (data == NULL && len != 0u)) {
        return EOS_ERR_ARG;
    }
    if (uart->ops->write == NULL) {
        return EOS_ERR_UNSUPPORTED;
    }
    return uart->ops->write(uart->ctx, data, len, written);
}

/** Write one byte: EOS_OK if taken, EOS_ERR_AGAIN if the transmitter is full. */
static inline eos_status_t eos_hal_uart_write_byte(const eos_hal_uart_t *uart, uint8_t byte)
{
    size_t written;
    return eos_hal_uart_write(uart, &byte, 1u, &written);
}

/** Non-blocking read; see ::eos_hal_uart_ops_t::read_byte. */
static inline eos_status_t eos_hal_uart_read_byte(const eos_hal_uart_t *uart, uint8_t *byte)
{
    if (uart == NULL || uart->ops == NULL || byte == NULL) {
        return EOS_ERR_ARG;
    }
    if (uart->ops->read_byte == NULL) {
        return EOS_ERR_UNSUPPORTED;
    }
    return uart->ops->read_byte(uart->ctx, byte);
}

/** Install the interrupt handler; @p handler NULL removes it. */
static inline eos_status_t eos_hal_uart_set_handler(const eos_hal_uart_t *uart,
                                                    eos_hal_uart_handler_t handler, void *arg)
{
    if (uart == NULL || uart->ops == NULL) {
        return EOS_ERR_ARG;
    }
    if (uart->ops->set_handler == NULL) {
        return EOS_ERR_UNSUPPORTED;
    }
    return uart->ops->set_handler(uart->ctx, handler, arg);
}

/** Enable or disable events. EOS_ERR_ARG for bits outside EOS_HAL_UART_EVENT_ALL. */
static inline eos_status_t eos_hal_uart_set_events(const eos_hal_uart_t *uart, uint32_t events,
                                                   bool enable)
{
    if (uart == NULL || uart->ops == NULL || (events & ~EOS_HAL_UART_EVENT_ALL) != 0u) {
        return EOS_ERR_ARG;
    }
    if (uart->ops->set_events == NULL) {
        return EOS_ERR_UNSUPPORTED;
    }
    return uart->ops->set_events(uart->ctx, events, enable);
}

/** Read and clear the error flags. */
static inline eos_status_t eos_hal_uart_take_errors(const eos_hal_uart_t *uart, uint32_t *flags)
{
    if (uart == NULL || uart->ops == NULL || flags == NULL) {
        return EOS_ERR_ARG;
    }
    if (uart->ops->take_errors == NULL) {
        return EOS_ERR_UNSUPPORTED;
    }
    return uart->ops->take_errors(uart->ctx, flags);
}

#ifdef __cplusplus
}
#endif
#endif /* EOS_HAL_UART_H */

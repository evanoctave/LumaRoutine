#include "eos/hal/mock/uart.h"

#include <stdint.h>
#include <string.h>

/* One byte arrives on the RX line. */
static eos_status_t rx_push(eos_hal_mock_uart_t *m, uint8_t byte)
{
    if (m->rx_count == EOS_HAL_MOCK_UART_RX) {
        m->errors |= EOS_HAL_UART_ERROR_OVERRUN; /* the new byte is the one lost */
        return EOS_ERR_FULL;
    }
    m->rx[(m->rx_head + m->rx_count) % EOS_HAL_MOCK_UART_RX] = byte;
    m->rx_count++;
    return EOS_OK;
}

static eos_status_t op_configure(void *ctx, const eos_hal_uart_config_t *cfg)
{
    eos_hal_mock_uart_t *m = ctx;
    m->cfg = *cfg;
    m->configured = true;
    m->rx_head = 0u;
    m->rx_count = 0u;
    m->errors = 0u;
    m->events = 0u;
    return EOS_OK;
}

static eos_status_t op_write(void *ctx, const uint8_t *data, size_t len, size_t *written)
{
    eos_hal_mock_uart_t *m = ctx;
    if (!m->configured) {
        return EOS_ERR_STATE;
    }
    size_t n = len < m->tx_space ? len : m->tx_space;
    if (len != 0u && n == 0u) {
        return EOS_ERR_AGAIN;
    }
    for (size_t i = 0u; i < n; i++) {
        if (m->tx_len < EOS_HAL_MOCK_UART_TX) {
            m->tx[m->tx_len++] = data[i];
        } else {
            m->tx_dropped++;
        }
        if (m->loopback) {
            (void)rx_push(m, data[i]); /* an overrun is reported through the error flags */
        }
    }
    if (m->tx_space != SIZE_MAX) {
        m->tx_space -= n;
    }
    *written = n;
    return EOS_OK;
}

static eos_status_t op_read_byte(void *ctx, uint8_t *byte)
{
    eos_hal_mock_uart_t *m = ctx;
    if (!m->configured) {
        return EOS_ERR_STATE;
    }
    if (m->rx_count == 0u) {
        return EOS_ERR_AGAIN;
    }
    *byte = m->rx[m->rx_head];
    m->rx_head = (m->rx_head + 1u) % EOS_HAL_MOCK_UART_RX;
    m->rx_count--;
    return EOS_OK;
}

static eos_status_t op_set_handler(void *ctx, eos_hal_uart_handler_t handler, void *arg)
{
    eos_hal_mock_uart_t *m = ctx;
    if (!m->configured) {
        return EOS_ERR_STATE;
    }
    m->handler = handler;
    m->handler_arg = arg;
    return EOS_OK;
}

static eos_status_t op_set_events(void *ctx, uint32_t events, bool enable)
{
    eos_hal_mock_uart_t *m = ctx;
    if (!m->configured) {
        return EOS_ERR_STATE;
    }
    m->events = enable ? (m->events | events) : (m->events & ~events);
    return EOS_OK;
}

static eos_status_t op_take_errors(void *ctx, uint32_t *flags)
{
    eos_hal_mock_uart_t *m = ctx;
    *flags = m->errors;
    m->errors = 0u;
    return EOS_OK;
}

static const eos_hal_uart_ops_t mock_ops = {
    op_configure, op_write, op_read_byte, op_set_handler, op_set_events, op_take_errors
};

eos_status_t eos_hal_mock_uart_init(eos_hal_mock_uart_t *m)
{
    if (m == NULL) {
        return EOS_ERR_ARG;
    }
    memset(m, 0, sizeof *m);
    m->handler = NULL;
    m->tx_space = SIZE_MAX;
    return EOS_OK;
}

eos_hal_uart_t eos_hal_mock_uart_iface(eos_hal_mock_uart_t *m)
{
    eos_hal_uart_t h = { m != NULL ? &mock_ops : NULL, m };
    return h;
}

eos_status_t eos_hal_mock_uart_inject(eos_hal_mock_uart_t *m, const uint8_t *data, size_t len)
{
    if (m == NULL || (data == NULL && len != 0u)) {
        return EOS_ERR_ARG;
    }
    if (!m->configured) {
        return EOS_ERR_STATE;
    }
    eos_status_t result = EOS_OK;
    for (size_t i = 0u; i < len; i++) {
        if (rx_push(m, data[i]) != EOS_OK) {
            result = EOS_ERR_FULL;
        }
    }
    return result;
}

eos_status_t eos_hal_mock_uart_inject_error(eos_hal_mock_uart_t *m, uint32_t flags)
{
    if (m == NULL) {
        return EOS_ERR_ARG;
    }
    m->errors |= flags;
    return EOS_OK;
}

eos_status_t eos_hal_mock_uart_set_loopback(eos_hal_mock_uart_t *m, bool on)
{
    if (m == NULL) {
        return EOS_ERR_ARG;
    }
    m->loopback = on;
    return EOS_OK;
}

eos_status_t eos_hal_mock_uart_set_tx_space(eos_hal_mock_uart_t *m, size_t space)
{
    if (m == NULL) {
        return EOS_ERR_ARG;
    }
    m->tx_space = space;
    return EOS_OK;
}

eos_status_t eos_hal_mock_uart_clear_tx(eos_hal_mock_uart_t *m)
{
    if (m == NULL) {
        return EOS_ERR_ARG;
    }
    m->tx_len = 0u;
    m->tx_dropped = 0u;
    return EOS_OK;
}

size_t eos_hal_mock_uart_run_irqs(eos_hal_mock_uart_t *m, size_t max_calls)
{
    size_t calls = 0u;
    while (m != NULL && m->handler != NULL && calls < max_calls) {
        uint32_t pending = 0u;
        if (m->rx_count != 0u) {
            pending |= EOS_HAL_UART_EVENT_RX;
        }
        if (m->tx_space != 0u) {
            pending |= EOS_HAL_UART_EVENT_TX_READY;
        }
        pending &= m->events;
        if (pending == 0u) {
            break;
        }
        m->handler(m->handler_arg, pending);
        calls++;
    }
    return calls;
}

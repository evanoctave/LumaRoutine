/* UART, SPI, I2C and CAN: interface wrappers and mocks. */
#include "eos/hal/mock/can.h"
#include "eos/hal/mock/i2c.h"
#include "eos/hal/mock/spi.h"
#include "eos/hal/mock/uart.h"
#include "utest.h"

static uint32_t rng_state = 0xC0FFEE11u;
static uint32_t rnd(uint32_t n) /* xorshift32, fixed seed */
{
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    return rng_state % n;
}

static const eos_hal_uart_config_t CFG_8N1 = { 115200u, 8u, 1u, EOS_HAL_UART_PARITY_NONE };

TEST(wrappers_reject_null_handles_and_missing_ops)
{
    static const eos_hal_uart_ops_t no_uart;
    static const eos_hal_spi_ops_t no_spi;
    static const eos_hal_i2c_ops_t no_i2c;
    static const eos_hal_can_ops_t no_can;
    const eos_hal_uart_t u = { &no_uart, NULL }, u0 = eos_hal_mock_uart_iface(NULL);
    const eos_hal_spi_t s = { &no_spi, NULL }, s0 = eos_hal_mock_spi_iface(NULL);
    const eos_hal_i2c_t i = { &no_i2c, NULL }, i0 = eos_hal_mock_i2c_iface(NULL);
    const eos_hal_can_t c = { &no_can, NULL }, c0 = eos_hal_mock_can_iface(NULL);
    const eos_hal_spi_config_t spi_cfg = { 1000u, 0u, EOS_HAL_SPI_MSB_FIRST };
    eos_hal_can_frame_t f = { 0 };
    uint8_t b = 0u;
    uint32_t flags;
    size_t n = 99u;

    EXPECT_EQ_INT(EOS_ERR_UNSUPPORTED, eos_hal_uart_configure(&u, &CFG_8N1));
    EXPECT_EQ_INT(EOS_ERR_UNSUPPORTED, eos_hal_uart_write(&u, &b, 1u, &n));
    EXPECT_EQ_UINT(0, n); /* cleared even on failure */
    EXPECT_EQ_INT(EOS_ERR_UNSUPPORTED, eos_hal_uart_write_byte(&u, b));
    EXPECT_EQ_INT(EOS_ERR_UNSUPPORTED, eos_hal_uart_read_byte(&u, &b));
    EXPECT_EQ_INT(EOS_ERR_UNSUPPORTED, eos_hal_uart_set_handler(&u, NULL, NULL));
    EXPECT_EQ_INT(EOS_ERR_UNSUPPORTED, eos_hal_uart_set_events(&u, 0u, true));
    EXPECT_EQ_INT(EOS_ERR_UNSUPPORTED, eos_hal_uart_take_errors(&u, &flags));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_uart_configure(&u0, &CFG_8N1));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_uart_write(&u0, &b, 1u, &n));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_uart_write(&u, NULL, 1u, &n));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_uart_write(&u, &b, 1u, NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_uart_read_byte(&u, NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_uart_set_handler(&u0, NULL, NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_uart_set_events(&u, 4u, true));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_uart_take_errors(&u, NULL));

    EXPECT_EQ_INT(EOS_ERR_UNSUPPORTED, eos_hal_spi_configure(&s, &spi_cfg));
    EXPECT_EQ_INT(EOS_ERR_UNSUPPORTED, eos_hal_spi_transfer(&s, &b, NULL, 1u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_spi_configure(&s0, &spi_cfg));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_spi_transfer(&s0, &b, NULL, 1u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_spi_transfer(&s, NULL, NULL, 1u));

    EXPECT_EQ_INT(EOS_ERR_UNSUPPORTED, eos_hal_i2c_write(&i, 1u, &b, 1u));
    EXPECT_EQ_INT(EOS_ERR_UNSUPPORTED, eos_hal_i2c_read(&i, 1u, &b, 1u));
    EXPECT_EQ_INT(EOS_ERR_UNSUPPORTED, eos_hal_i2c_write_read(&i, 1u, &b, 1u, &b, 1u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_i2c_write(&i0, 1u, &b, 1u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_i2c_write(&i, 0x80u, &b, 1u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_i2c_write(&i, 1u, NULL, 1u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_i2c_read(&i, 1u, &b, 0u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_i2c_read(&i, 1u, NULL, 1u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_i2c_read(&i, 0x80u, &b, 1u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_i2c_write_read(&i, 1u, &b, 0u, &b, 1u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_i2c_write_read(&i, 1u, &b, 1u, &b, 0u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_i2c_write_read(&i, 1u, NULL, 1u, &b, 1u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_i2c_write_read(&i, 1u, &b, 1u, NULL, 1u));

    EXPECT_EQ_INT(EOS_ERR_UNSUPPORTED, eos_hal_can_configure(&c, 1u));
    EXPECT_EQ_INT(EOS_ERR_UNSUPPORTED, eos_hal_can_send(&c, &f));
    EXPECT_EQ_INT(EOS_ERR_UNSUPPORTED, eos_hal_can_receive(&c, &f));
    EXPECT_EQ_INT(EOS_ERR_UNSUPPORTED, eos_hal_can_set_filter(&c, 0u, NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_can_configure(&c, 0u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_can_send(&c0, &f));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_can_receive(&c, NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_can_set_filter(&c0, 0u, NULL));
    f.dlc = 9u;
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_can_send(&c, &f));
    f.dlc = 0u;
    f.id = EOS_HAL_CAN_STD_ID_MAX + 1u;
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_can_send(&c, &f));
    f.extended = true;
    f.id = EOS_HAL_CAN_EXT_ID_MAX + 1u;
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_can_send(&c, &f));
    const eos_hal_can_filter_t wide = { 0u, 0x800u, false };
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_can_set_filter(&c, 0u, &wide));
}

TEST(uart_configure_write_and_loopback)
{
    static eos_hal_mock_uart_t m;
    ASSERT_EQ_INT(EOS_OK, eos_hal_mock_uart_init(&m));
    const eos_hal_uart_t u = eos_hal_mock_uart_iface(&m);
    uint8_t b = 0x5Au;
    size_t n = 0u;
    EXPECT_EQ_INT(EOS_ERR_STATE, eos_hal_uart_write_byte(&u, 1u));
    EXPECT_EQ_INT(EOS_ERR_STATE, eos_hal_uart_read_byte(&u, &b));
    EXPECT_EQ_INT(EOS_ERR_STATE, eos_hal_uart_set_events(&u, EOS_HAL_UART_EVENT_RX, true));
    EXPECT_EQ_INT(EOS_ERR_STATE, eos_hal_uart_set_handler(&u, NULL, NULL));
    EXPECT_EQ_INT(EOS_ERR_STATE, eos_hal_mock_uart_inject(&m, &b, 1u));

    eos_hal_uart_config_t bad = CFG_8N1;
    bad.baud = 0u;
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_uart_configure(&u, &bad));
    bad = CFG_8N1;
    bad.data_bits = 9u;
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_uart_configure(&u, &bad));
    bad = CFG_8N1;
    bad.stop_bits = 0u;
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_uart_configure(&u, &bad));
    bad = CFG_8N1;
    bad.parity = (eos_hal_uart_parity_t)3;
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_uart_configure(&u, &bad));
    ASSERT_EQ_INT(EOS_OK, eos_hal_uart_configure(&u, &CFG_8N1));

    EXPECT_EQ_INT(EOS_ERR_AGAIN, eos_hal_uart_read_byte(&u, &b));
    EXPECT_EQ_INT(0x5A, b); /* untouched */
    EXPECT_EQ_INT(EOS_OK, eos_hal_uart_write(&u, NULL, 0u, &n));
    (void)eos_hal_mock_uart_set_tx_space(&m, 3u);
    EXPECT_EQ_INT(EOS_OK, eos_hal_uart_write(&u, (const uint8_t *)"hello", 5u, &n));
    EXPECT_EQ_UINT(3, n); /* partial write */
    EXPECT_EQ_INT(EOS_ERR_AGAIN, eos_hal_uart_write_byte(&u, 'x'));
    EXPECT_EQ_MEM("hel", m.tx, 3u);
    (void)eos_hal_mock_uart_set_tx_space(&m, SIZE_MAX);
    (void)eos_hal_mock_uart_clear_tx(&m);
    (void)eos_hal_mock_uart_set_loopback(&m, true);
    EXPECT_EQ_INT(EOS_OK, eos_hal_uart_write_byte(&u, 'z'));
    EXPECT_EQ_INT(EOS_OK, eos_hal_uart_read_byte(&u, &b));
    EXPECT_EQ_INT('z', b);
    for (size_t k = 0u; k < EOS_HAL_MOCK_UART_TX; k++) {
        (void)eos_hal_uart_write_byte(&u, 'q');
    }
    EXPECT_EQ_UINT(1, m.tx_dropped);

    uint32_t flags = 0u;
    (void)eos_hal_uart_take_errors(&u, &flags);
    EXPECT_EQ_UINT(EOS_HAL_UART_ERROR_OVERRUN, flags); /* loopback filled RX */
    (void)eos_hal_mock_uart_inject_error(&m, EOS_HAL_UART_ERROR_PARITY);
    (void)eos_hal_uart_take_errors(&u, &flags);
    EXPECT_EQ_UINT(EOS_HAL_UART_ERROR_PARITY, flags);
    (void)eos_hal_uart_take_errors(&u, &flags);
    EXPECT_EQ_UINT(0, flags);

    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_mock_uart_init(NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_mock_uart_inject(&m, NULL, 1u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_mock_uart_inject_error(NULL, 0u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_mock_uart_set_loopback(NULL, true));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_mock_uart_set_tx_space(NULL, 0u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_mock_uart_clear_tx(NULL));
    EXPECT_EQ_UINT(0, eos_hal_mock_uart_run_irqs(NULL, 1u));
}

struct echo {
    eos_hal_uart_t uart;
    const char *pending; /* bytes still to send */
    char got[8];
    size_t got_len;
};

static void echo_irq(void *arg, uint32_t events)
{
    struct echo *e = arg;
    uint8_t b;
    if ((events & EOS_HAL_UART_EVENT_RX) != 0u && eos_hal_uart_read_byte(&e->uart, &b) == EOS_OK &&
        e->got_len < sizeof e->got - 1u) {
        e->got[e->got_len++] = (char)b;
    }
    if ((events & EOS_HAL_UART_EVENT_TX_READY) != 0u) {
        if (*e->pending != '\0') {
            (void)eos_hal_uart_write_byte(&e->uart, (uint8_t)*e->pending++);
        } else {
            (void)eos_hal_uart_set_events(&e->uart, EOS_HAL_UART_EVENT_TX_READY, false);
        }
    }
}

TEST(uart_interrupts_are_level_triggered)
{
    static eos_hal_mock_uart_t m;
    static struct echo e;
    (void)eos_hal_mock_uart_init(&m);
    e.uart = eos_hal_mock_uart_iface(&m);
    e.pending = "ok";
    ASSERT_EQ_INT(EOS_OK, eos_hal_uart_configure(&e.uart, &CFG_8N1));
    (void)eos_hal_uart_set_handler(&e.uart, echo_irq, &e);
    (void)eos_hal_mock_uart_inject(&m, (const uint8_t *)"abc", 3u);
    EXPECT_EQ_UINT(0, eos_hal_mock_uart_run_irqs(&m, 10u)); /* nothing enabled */
    (void)eos_hal_uart_set_events(&e.uart, EOS_HAL_UART_EVENT_ALL, true);
    EXPECT_EQ_UINT(3, eos_hal_mock_uart_run_irqs(&m, 100u));
    EXPECT_EQ_STR("abc", e.got);
    EXPECT_EQ_UINT(2, m.tx_len);
    EXPECT_EQ_MEM("ok", m.tx, 2u);
    (void)eos_hal_uart_set_events(&e.uart, EOS_HAL_UART_EVENT_TX_READY, true);
    e.pending = "0123456789";
    EXPECT_EQ_UINT(4, eos_hal_mock_uart_run_irqs(&m, 4u)); /* bounded */
}

TEST(uart_random_rx_against_model)
{
    static eos_hal_mock_uart_t m;
    (void)eos_hal_mock_uart_init(&m);
    const eos_hal_uart_t u = eos_hal_mock_uart_iface(&m);
    (void)eos_hal_uart_configure(&u, &CFG_8N1);
    uint8_t model[EOS_HAL_MOCK_UART_RX];
    size_t count = 0u;
    bool overrun = false;
    for (int step = 0; step < 5000; step++) {
        if (rnd(100u) < 55u) {
            uint8_t b = (uint8_t)rnd(256u);
            eos_status_t want = count < EOS_HAL_MOCK_UART_RX ? EOS_OK : EOS_ERR_FULL;
            ASSERT_EQ_INT(want, eos_hal_mock_uart_inject(&m, &b, 1u));
            if (want == EOS_OK) {
                model[count++] = b;
            } else {
                overrun = true;
            }
        } else {
            uint8_t b = 0u;
            eos_status_t st = eos_hal_uart_read_byte(&u, &b);
            ASSERT_EQ_INT(count == 0u ? EOS_ERR_AGAIN : EOS_OK, st);
            if (st == EOS_OK) {
                ASSERT_EQ_INT(model[0], b);
                count--;
                memmove(model, model + 1, count);
            }
        }
    }
    uint32_t flags = 0u;
    (void)eos_hal_uart_take_errors(&u, &flags);
    EXPECT_EQ_INT(overrun, (flags & EOS_HAL_UART_ERROR_OVERRUN) != 0u);
}

/* Answers each byte with the previous one, as a shift register would. */
static uint8_t shift_device(void *arg, uint8_t mosi, size_t index)
{
    uint8_t *held = arg;
    uint8_t out = index == 0u ? 0xA5u : *held;
    *held = mosi;
    return out;
}

TEST(spi_records_scripts_and_device)
{
    static eos_hal_mock_spi_t m;
    ASSERT_EQ_INT(EOS_OK, eos_hal_mock_spi_init(&m));
    const eos_hal_spi_t s = eos_hal_mock_spi_iface(&m);
    const eos_hal_spi_config_t cfg = { 1000000u, 3u, EOS_HAL_SPI_MSB_FIRST };
    eos_hal_spi_config_t bad = cfg;
    const uint8_t tx[3] = { 0x9Fu, 0x01u, 0x02u };
    uint8_t rx[3] = { 0 };

    EXPECT_EQ_INT(EOS_ERR_STATE, eos_hal_spi_transfer(&s, tx, rx, 3u));
    bad.mode = 4u;
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_spi_configure(&s, &bad));
    bad = cfg;
    bad.max_hz = 0u;
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_spi_configure(&s, &bad));
    bad = cfg;
    bad.order = (eos_hal_spi_order_t)2;
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_spi_configure(&s, &bad));
    ASSERT_EQ_INT(EOS_OK, eos_hal_spi_configure(&s, &cfg));

    const uint8_t answer[2] = { 0x11u, 0x22u };
    ASSERT_EQ_INT(EOS_OK, eos_hal_mock_spi_respond(&m, answer, 2u));
    EXPECT_EQ_INT(EOS_OK, eos_hal_spi_transfer(&s, tx, rx, 3u));
    EXPECT_EQ_INT(0x11, rx[0]);
    EXPECT_EQ_INT(0x22, rx[1]);
    EXPECT_EQ_INT(0xFF, rx[2]); /* script used up */
    EXPECT_EQ_INT(EOS_OK, eos_hal_spi_transfer(&s, NULL, rx, 2u));
    EXPECT_EQ_INT(EOS_OK, eos_hal_spi_transfer(&s, tx, NULL, 0u));
    EXPECT_EQ_UINT(2, m.record_count);
    EXPECT_EQ_UINT(3, m.records[1].offset);
    EXPECT_EQ_MEM(tx, m.mosi, 3u);
    EXPECT_EQ_INT(0xFF, m.mosi[3]); /* fill byte */

    uint8_t held = 0u;
    ASSERT_EQ_INT(EOS_OK, eos_hal_mock_spi_set_device(&m, shift_device, &held));
    EXPECT_EQ_INT(EOS_OK, eos_hal_spi_transfer(&s, tx, rx, 3u));
    EXPECT_EQ_INT(0xA5, rx[0]);
    EXPECT_EQ_INT(0x9F, rx[1]);
    EXPECT_EQ_INT(0x01, rx[2]);

    ASSERT_EQ_INT(EOS_OK, eos_hal_mock_spi_fail_next(&m, EOS_ERR_IO));
    EXPECT_EQ_INT(EOS_ERR_IO, eos_hal_spi_transfer(&s, tx, rx, 3u));
    EXPECT_EQ_INT(EOS_OK, eos_hal_spi_transfer(&s, tx, rx, 3u));

    static uint8_t big[EOS_HAL_MOCK_SPI_BYTES];
    EXPECT_EQ_INT(EOS_OK, eos_hal_spi_transfer(&s, big, NULL, sizeof big)); /* too big to log */
    EXPECT_EQ_UINT(1, m.records_dropped);
    for (size_t k = 0u; k < EOS_HAL_MOCK_SPI_TRANSFERS; k++) {
        EXPECT_EQ_INT(EOS_OK, eos_hal_spi_transfer(&s, tx, NULL, 1u));
    }
    EXPECT_EQ_UINT(EOS_HAL_MOCK_SPI_TRANSFERS, m.record_count);

    EXPECT_EQ_INT(EOS_ERR_FULL, eos_hal_mock_spi_respond(&m, big, EOS_HAL_MOCK_SPI_RESPONSES));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_mock_spi_respond(&m, NULL, 1u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_mock_spi_init(NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_mock_spi_set_device(NULL, NULL, NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_mock_spi_fail_next(&m, EOS_OK));
}

TEST(i2c_devices_addresses_and_faults)
{
    static eos_hal_mock_i2c_t m;
    static eos_hal_mock_i2c_dev_t d[EOS_HAL_MOCK_I2C_DEVICES + 1u];
    ASSERT_EQ_INT(EOS_OK, eos_hal_mock_i2c_init(&m));
    for (size_t k = 0u; k < EOS_HAL_MOCK_I2C_DEVICES; k++) {
        (void)eos_hal_mock_i2c_dev_init(&d[k], (uint8_t)(0x10u + k));
        ASSERT_EQ_INT(EOS_OK, eos_hal_mock_i2c_attach(&m, &d[k]));
    }
    (void)eos_hal_mock_i2c_dev_init(&d[8], 0x10u);
    EXPECT_EQ_INT(EOS_ERR_EXISTS, eos_hal_mock_i2c_attach(&m, &d[8]));
    d[8].addr = 0x7Fu;
    EXPECT_EQ_INT(EOS_ERR_FULL, eos_hal_mock_i2c_attach(&m, &d[8]));
    const eos_hal_i2c_t i = eos_hal_mock_i2c_iface(&m);
    const uint8_t msg[4] = { 0xFEu, 1u, 2u, 3u }; /* register 254, then wraps */
    uint8_t in[3] = { 0 };

    EXPECT_EQ_INT(EOS_OK, eos_hal_i2c_write(&i, 0x10u, NULL, 0u)); /* probe */
    EXPECT_EQ_INT(EOS_HAL_I2C_ERR_ADDR_NACK, eos_hal_i2c_write(&i, 0x30u, NULL, 0u));
    EXPECT_EQ_INT(EOS_OK, eos_hal_i2c_write(&i, 0x11u, msg, 4u));
    EXPECT_EQ_INT(1, d[1].regs[254]);
    EXPECT_EQ_INT(3, d[1].regs[0]);
    EXPECT_EQ_INT(0, d[0].regs[254]); /* other devices untouched */
    EXPECT_EQ_INT(EOS_OK, eos_hal_i2c_write_read(&i, 0x11u, msg, 1u, in, 3u));
    EXPECT_EQ_MEM(&msg[1], in, 3u);
    EXPECT_EQ_INT(EOS_OK, eos_hal_i2c_write(&i, 0x11u, msg, 1u));
    EXPECT_EQ_INT(EOS_OK, eos_hal_i2c_read(&i, 0x11u, in, 1u));
    EXPECT_EQ_INT(1, in[0]);

    const uint8_t over[4] = { 0x20u, 9u, 9u, 9u };
    (void)eos_hal_mock_i2c_nack_after(&m, 2u);
    EXPECT_EQ_INT(EOS_HAL_I2C_ERR_DATA_NACK, eos_hal_i2c_write(&i, 0x10u, over, 4u));
    EXPECT_EQ_INT(9, d[0].regs[0x20]);
    EXPECT_EQ_INT(0, d[0].regs[0x21]);
    (void)eos_hal_mock_i2c_nack_after(&m, 0u);
    EXPECT_EQ_INT(EOS_HAL_I2C_ERR_DATA_NACK, eos_hal_i2c_write_read(&i, 0x10u, over, 1u, in, 1u));
    (void)eos_hal_mock_i2c_nack_after(&m, 1u);
    EXPECT_EQ_INT(EOS_OK, eos_hal_i2c_write(&i, 0x10u, over, 1u)); /* used up, no effect */
    EXPECT_EQ_INT(EOS_OK, eos_hal_i2c_write(&i, 0x10u, over, 4u));

    (void)eos_hal_mock_i2c_set_stuck(&m, true);
    EXPECT_EQ_INT(EOS_HAL_I2C_ERR_TIMEOUT, eos_hal_i2c_read(&i, 0x10u, in, 1u));
    EXPECT_EQ_INT(EOS_HAL_I2C_ERR_TIMEOUT, eos_hal_i2c_read(&i, 0x10u, in, 1u));
    (void)eos_hal_mock_i2c_set_stuck(&m, false);
    (void)eos_hal_mock_i2c_fail_next(&m, EOS_HAL_I2C_ERR_BUS);
    EXPECT_EQ_INT(EOS_HAL_I2C_ERR_BUS, eos_hal_i2c_read(&i, 0x10u, in, 1u));
    EXPECT_EQ_INT(EOS_OK, eos_hal_i2c_read(&i, 0x10u, in, 1u));

    EXPECT_EQ_INT(EOS_HAL_MOCK_I2C_WRITE, m.log[0].kind);
    EXPECT_EQ_INT(EOS_HAL_I2C_ERR_ADDR_NACK, m.log[1].status);
    while (m.log_count < EOS_HAL_MOCK_I2C_LOG) {
        (void)eos_hal_i2c_write(&i, 0x10u, NULL, 0u);
    }
    EXPECT_EQ_INT(EOS_OK, eos_hal_i2c_write(&i, 0x10u, NULL, 0u));
    EXPECT_EQ_UINT(1, m.log_dropped);

    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_mock_i2c_init(NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_mock_i2c_dev_init(&d[8], 0x80u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_mock_i2c_attach(&m, NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_mock_i2c_nack_after(NULL, 0u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_mock_i2c_fail_next(&m, EOS_OK));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_mock_i2c_set_stuck(NULL, true));
}

TEST(i2c_random_against_register_model)
{
    static eos_hal_mock_i2c_t m;
    static eos_hal_mock_i2c_dev_t d;
    uint8_t model[256] = { 0 };
    uint8_t pointer = 0u;
    (void)eos_hal_mock_i2c_init(&m);
    (void)eos_hal_mock_i2c_dev_init(&d, 0x50u);
    (void)eos_hal_mock_i2c_attach(&m, &d);
    const eos_hal_i2c_t i = eos_hal_mock_i2c_iface(&m);
    for (int step = 0; step < 2000; step++) {
        uint8_t buf[9];
        size_t len = 1u + rnd(8u);
        if (rnd(2u) != 0u) {
            for (size_t k = 0u; k <= len; k++) {
                buf[k] = (uint8_t)rnd(256u);
            }
            ASSERT_EQ_INT(EOS_OK, eos_hal_i2c_write(&i, 0x50u, buf, len + 1u));
            pointer = buf[0];
            for (size_t k = 1u; k <= len; k++) {
                model[pointer++] = buf[k];
            }
        } else {
            ASSERT_EQ_INT(EOS_OK, eos_hal_i2c_read(&i, 0x50u, buf, len));
            for (size_t k = 0u; k < len; k++) {
                ASSERT_EQ_INT(model[pointer++], buf[k]);
            }
        }
    }
}

static eos_hal_can_frame_t frame(uint32_t id, bool ext, uint8_t dlc)
{
    eos_hal_can_frame_t f = { id, ext, false, dlc, { 1, 2, 3, 4, 5, 6, 7, 8 } };
    return f;
}

TEST(can_delivery_filters_and_errors)
{
    static eos_hal_mock_can_bus_t bus;
    static eos_hal_mock_can_node_t n[EOS_HAL_MOCK_CAN_NODES + 1u];
    ASSERT_EQ_INT(EOS_OK, eos_hal_mock_can_bus_init(&bus));
    for (size_t k = 0u; k <= EOS_HAL_MOCK_CAN_NODES; k++) {
        (void)eos_hal_mock_can_node_init(&n[k]);
    }
    for (size_t k = 0u; k < 3u; k++) {
        ASSERT_EQ_INT(EOS_OK, eos_hal_mock_can_attach(&bus, &n[k]));
    }
    const eos_hal_can_t a = eos_hal_mock_can_iface(&n[0]);
    const eos_hal_can_t b = eos_hal_mock_can_iface(&n[1]);
    const eos_hal_can_t c = eos_hal_mock_can_iface(&n[2]);
    eos_hal_can_frame_t f = frame(0x123u, false, 2u), got;

    EXPECT_EQ_INT(EOS_ERR_STATE, eos_hal_can_send(&a, &f));
    EXPECT_EQ_INT(EOS_ERR_STATE, eos_hal_can_receive(&a, &got));
    EXPECT_EQ_INT(EOS_ERR_STATE, eos_hal_can_set_filter(&a, 0u, NULL));
    ASSERT_EQ_INT(EOS_OK, eos_hal_can_configure(&a, 500000u));
    EXPECT_EQ_INT(EOS_OK, eos_hal_can_send(&a, &f));
    EXPECT_EQ_INT(EOS_ERR_EMPTY, eos_hal_mock_can_step(&bus)); /* nobody to acknowledge */
    (void)eos_hal_can_configure(&b, 500000u);
    (void)eos_hal_can_configure(&c, 250000u); /* wrong bit rate */
    EXPECT_EQ_UINT(1, eos_hal_mock_can_run(&bus));
    ASSERT_EQ_INT(EOS_OK, eos_hal_can_receive(&b, &got));
    EXPECT_EQ_UINT(0x123, got.id);
    EXPECT_EQ_INT(2, got.data[1]);
    EXPECT_EQ_INT(0, got.data[2]); /* bytes past dlc are cleared */
    EXPECT_EQ_INT(EOS_ERR_AGAIN, eos_hal_can_receive(&a, &got)); /* not to itself */
    EXPECT_EQ_INT(EOS_ERR_AGAIN, eos_hal_can_receive(&c, &got));

    const eos_hal_can_filter_t flt = { 0x100u, 0x700u, false };
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_hal_can_set_filter(&b, EOS_HAL_MOCK_CAN_FILTERS, &flt));
    ASSERT_EQ_INT(EOS_OK, eos_hal_can_set_filter(&b, 7u, &flt));
    const eos_hal_can_frame_t traffic[3] = {
        frame(0x1FFu, false, 8u), frame(0x200u, false, 0u), frame(0x100u, true, 1u) };
    for (size_t k = 0u; k < 3u; k++) {
        EXPECT_EQ_INT(EOS_OK, eos_hal_can_send(&a, &traffic[k]));
    }
    EXPECT_EQ_INT(EOS_ERR_BUSY, eos_hal_can_send(&a, &f)); /* three mailboxes */
    EXPECT_EQ_UINT(3, eos_hal_mock_can_run(&bus));
    ASSERT_EQ_INT(EOS_OK, eos_hal_can_receive(&b, &got));
    EXPECT_EQ_UINT(0x1FF, got.id);
    EXPECT_EQ_INT(EOS_ERR_AGAIN, eos_hal_can_receive(&b, &got));
    ASSERT_EQ_INT(EOS_OK, eos_hal_can_set_filter(&b, 7u, NULL)); /* accept all again */

    for (size_t k = 0u; k < EOS_HAL_MOCK_CAN_RX + 2u; k++) {
        (void)eos_hal_can_send(&a, &f);
        (void)eos_hal_mock_can_run(&bus);
    }
    EXPECT_EQ_UINT(2, n[1].rx_overruns);
    EXPECT_EQ_UINT(EOS_HAL_MOCK_CAN_RX, n[1].rx_count);

    ASSERT_EQ_INT(EOS_OK, eos_hal_mock_can_set_bus_off(&n[0], true));
    EXPECT_EQ_INT(EOS_ERR_IO, eos_hal_can_send(&a, &f));
    (void)eos_hal_mock_can_set_bus_off(&n[0], false);
    EXPECT_EQ_INT(EOS_OK, eos_hal_can_send(&a, &f));

    EXPECT_EQ_INT(EOS_ERR_EXISTS, eos_hal_mock_can_attach(&bus, &n[0]));
    for (size_t k = 3u; k < EOS_HAL_MOCK_CAN_NODES; k++) {
        EXPECT_EQ_INT(EOS_OK, eos_hal_mock_can_attach(&bus, &n[k]));
    }
    EXPECT_EQ_INT(EOS_ERR_FULL, eos_hal_mock_can_attach(&bus, &n[8]));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_mock_can_attach(&bus, NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_mock_can_bus_init(NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_mock_can_node_init(NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_mock_can_set_bus_off(NULL, true));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_hal_mock_can_step(NULL));
    EXPECT_EQ_UINT(0, eos_hal_mock_can_run(NULL));
}

/* Model of arbitration: spell out the bits on the wire and compare them in order. */
static void wire_bits(const eos_hal_can_frame_t *f, char out[40])
{
    size_t n = 0u;
    uint32_t base = f->extended ? f->id >> 18 : f->id;
    for (int b = 10; b >= 0; b--) {
        out[n++] = (char)('0' + ((base >> b) & 1u));
    }
    if (f->extended) {
        out[n++] = '1'; /* SRR */
        out[n++] = '1'; /* IDE */
        for (int b = 17; b >= 0; b--) {
            out[n++] = (char)('0' + ((f->id >> b) & 1u));
        }
        out[n++] = f->remote ? '1' : '0';
    } else {
        out[n++] = f->remote ? '1' : '0';
        out[n++] = '0'; /* IDE */
    }
    out[n] = '\0';
}

TEST(can_random_arbitration_order)
{
    static eos_hal_mock_can_bus_t bus;
    static eos_hal_mock_can_node_t tx[2], rx;
    (void)eos_hal_mock_can_bus_init(&bus);
    (void)eos_hal_mock_can_node_init(&tx[0]);
    (void)eos_hal_mock_can_node_init(&tx[1]);
    (void)eos_hal_mock_can_node_init(&rx);
    (void)eos_hal_mock_can_attach(&bus, &tx[0]);
    (void)eos_hal_mock_can_attach(&bus, &tx[1]);
    (void)eos_hal_mock_can_attach(&bus, &rx);
    const eos_hal_can_t h[2] = {
        eos_hal_mock_can_iface(&tx[0]), eos_hal_mock_can_iface(&tx[1]) };
    const eos_hal_can_t r = eos_hal_mock_can_iface(&rx);
    (void)eos_hal_can_configure(&h[0], 1000u);
    (void)eos_hal_can_configure(&h[1], 1000u);
    (void)eos_hal_can_configure(&r, 1000u);
    for (int round = 0; round < 500; round++) {
        for (size_t k = 0u; k < 6u; k++) {
            /* Few distinct base IDs, so standard/extended collisions happen often. */
            bool ext = rnd(2u) != 0u;
            eos_hal_can_frame_t f = frame(ext ? (rnd(4u) << 18) | rnd(3u) : rnd(4u), ext, 0u);
            f.remote = rnd(2u) != 0u;
            ASSERT_EQ_INT(EOS_OK, eos_hal_can_send(&h[k / 3u], &f));
        }
        ASSERT_EQ_UINT(6, eos_hal_mock_can_run(&bus));
        char prev[40] = "";
        eos_hal_can_frame_t got;
        /* rx hears both senders, so it sees the bus order. */
        for (size_t k = 0u; k < 6u; k++) {
            ASSERT_EQ_INT(EOS_OK, eos_hal_can_receive(&r, &got));
            char bits[40];
            wire_bits(&got, bits);
            ASSERT_TRUE(strcmp(prev, bits) <= 0);
            memcpy(prev, bits, sizeof prev);
        }
        (void)eos_hal_can_configure(&h[0], 1000u); /* drop what the senders heard */
        (void)eos_hal_can_configure(&h[1], 1000u);
    }
}

int main(void)
{
    RUN_TEST(wrappers_reject_null_handles_and_missing_ops);
    RUN_TEST(uart_configure_write_and_loopback);
    RUN_TEST(uart_interrupts_are_level_triggered);
    RUN_TEST(uart_random_rx_against_model);
    RUN_TEST(spi_records_scripts_and_device);
    RUN_TEST(i2c_devices_addresses_and_faults);
    RUN_TEST(i2c_random_against_register_model);
    RUN_TEST(can_delivery_filters_and_errors);
    RUN_TEST(can_random_arbitration_order);
    return UTEST_REPORT();
}

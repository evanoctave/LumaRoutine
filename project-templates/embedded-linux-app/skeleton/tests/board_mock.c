#include "board_mock.h"

#include <errno.h>

static void record(struct board_mock *mock, char event) {
    if (mock->length + 1 < sizeof mock->log) {
        mock->log[mock->length++] = event;
    }
}

static int led_set(void *ctx, bool on) {
    struct board_mock *mock = ctx;
    record(mock, on ? '1' : '0');
    mock->set_calls++;
    return mock->set_calls == mock->fail_on_set ? -EIO : 0;
}

static void delay_ms(void *ctx, unsigned ms) {
    struct board_mock *mock = ctx;
    record(mock, 'd');
    mock->delayed_ms += ms;
}

struct board board_mock_init(struct board_mock *mock) {
    *mock = (struct board_mock){0};
    return (struct board){.led_set = led_set, .delay_ms = delay_ms, .ctx = mock};
}

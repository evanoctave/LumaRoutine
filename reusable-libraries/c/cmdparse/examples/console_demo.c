/**
 * @file console_demo.c
 * @brief The interpreter on stdin/stdout with three commands. On a target, on_write would send
 *        to a UART and the loop would feed received bytes.
 */
#include <stdio.h>

#include "eos/cmdparse.h"

typedef struct {
    bool led_on; /* stands in for a GPIO pin */
} board_t;

static eos_status_t cmd_add(eos_cmdparse_t *cli, size_t argc, char *const argv[])
{
    int64_t sum = 0;
    for (size_t i = 1; i < argc; i++) {
        int32_t value = 0;
        eos_status_t st = eos_cmdparse_parse_i32(argv[i], INT32_MIN, INT32_MAX, &value);
        if (st != EOS_OK) {
            return st;
        }
        sum += value;
    }
    if (sum < INT32_MIN || sum > INT32_MAX) {
        return EOS_ERR_OVERFLOW;
    }
    eos_cmdparse_put_i32(cli, (int32_t)sum);
    eos_cmdparse_puts(cli, "\r\n");
    return EOS_OK;
}

static eos_status_t cmd_led(eos_cmdparse_t *cli, size_t argc, char *const argv[])
{
    board_t *board = eos_cmdparse_context(cli);
    if (argc == 2u) {
        eos_status_t st = eos_cmdparse_parse_bool(argv[1], &board->led_on);
        if (st != EOS_OK) {
            return st;
        }
    }
    eos_cmdparse_puts(cli, board->led_on ? "led on\r\n" : "led off\r\n");
    return EOS_OK;
}

static eos_status_t cmd_sum8(eos_cmdparse_t *cli, size_t argc, char *const argv[])
{
    uint8_t bytes[16];
    size_t len = 0;
    (void)argc;
    eos_status_t st = eos_cmdparse_parse_hex(argv[1], bytes, sizeof(bytes), &len);
    if (st != EOS_OK) {
        return st;
    }
    unsigned sum = 0;
    for (size_t i = 0; i < len; i++) {
        sum = (sum + bytes[i]) & 0xFFu;
    }
    eos_cmdparse_put_u32(cli, (uint32_t)len);
    eos_cmdparse_puts(cli, " bytes, sum8 = ");
    eos_cmdparse_put_u32(cli, sum);
    eos_cmdparse_puts(cli, "\r\n");
    return EOS_OK;
}

static const eos_cmdparse_cmd_t commands[] = {
    {"add", "<n> [n...]  sum of integers (decimal, 0x, 0b)", cmd_add, 1, 8},
    {"led", "[on|off]    show or set the simulated LED", cmd_led, 0, 1},
    {"sum8", "<hex>       8-bit checksum of up to 16 bytes", cmd_sum8, 1, 1},
};

static void on_write(void *ctx, const char *text, size_t len)
{
    (void)ctx;
    (void)fwrite(text, 1u, len, stdout);
    (void)fflush(stdout);
}

int main(void)
{
    board_t board = {false};
    eos_cmdparse_t cli;
    char line[80];

    if (eos_cmdparse_init(&cli, commands, sizeof(commands) / sizeof(commands[0]), line,
                          sizeof(line), on_write, &board) != EOS_OK ||
        eos_cmdparse_set_prompt(&cli, "> ") != EOS_OK) {
        return 1;
    }
    /* Echo stays off: a host terminal already echoes. Ctrl-D ends the program. */
    int c;
    int last = '\n';
    while ((c = getchar()) != EOF) {
        (void)eos_cmdparse_feed(&cli, (char)c); /* errors have already been printed */
        last = c;
    }
    if (last != '\n' && last != '\r') {
        (void)eos_cmdparse_feed(&cli, '\n');
    }
    return 0;
}

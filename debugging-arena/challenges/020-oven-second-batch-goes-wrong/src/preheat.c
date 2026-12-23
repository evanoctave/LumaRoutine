#include "preheat.h"

#include <stdint.h>

#include "oven_hw.h"
#include "uart_console.h"

#define LINE_MAX_LEN 24u

static uint32_t append(char *line, uint32_t len, const char *text)
{
    while (*text != '\0' && len < LINE_MAX_LEN - 1u) {
        line[len++] = *text++;
    }
    line[len] = '\0';
    return len;
}

static uint32_t append_temp(char *line, uint32_t len, int32_t decic)
{
    char digits[8];
    int i = (int)sizeof digits - 1;
    uint32_t v = (decic < 0) ? 0u : (uint32_t)decic;

    digits[i] = '\0';
    digits[--i] = (char)('0' + v % 10u);
    digits[--i] = '.';
    v /= 10u;
    do {
        digits[--i] = (char)('0' + v % 10u);
        v /= 10u;
    } while (v != 0u && i > 0);
    return append(line, len, &digits[i]);
}

heater_result_t preheat(const heater_cfg_t *cfg)
{
    static const char *const outcome[] = { "ramped", "warm", "DOOR", "SLOW" };
    char line[LINE_MAX_LEN];
    uint32_t len = append(line, 0, "preheat ");

    len = append_temp(line, len, oven_temp_decic());
    len = append(line, len, " C: ");

    heater_result_t result = heater_soft_start(cfg);

    append(line, len, outcome[result]);
    console_puts(line);
    console_puts("\n");
    return result;
}

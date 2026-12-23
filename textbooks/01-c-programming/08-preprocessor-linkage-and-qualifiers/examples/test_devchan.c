#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "devchan.h"

static volatile uint32_t status_reg;
static volatile uint32_t data_reg;

int main(void)
{
    static const devchan_config_t cfg = {&status_reg, &data_reg, 100u, 10u};
    devchan_t *a = NULL, *b = NULL, *c = NULL;
    uint16_t s = 7u;

    assert(devchan_open(NULL, &cfg) == DEVCHAN_ERR_ARG);
    assert(devchan_open(&a, &cfg) == DEVCHAN_OK);
    assert(devchan_open(&b, &cfg) == DEVCHAN_OK && a != b);
    assert(devchan_open(&c, &cfg) == DEVCHAN_ERR_FULL && c == NULL);

    assert(devchan_read(a, &s) == DEVCHAN_ERR_TIMEOUT && s == 7u);
    status_reg = DEVCHAN_READY;
    data_reg = 100u;
    assert(devchan_read(a, &s) == DEVCHAN_OK && s == 100u);
    data_reg = 101u;
    assert(devchan_read(a, &s) == DEVCHAN_ERR_RANGE && s == 101u);
    assert(devchan_samples(a) == 2u && devchan_samples(b) == 0u);

    /* Every code in the list has its own text. */
#define CHECK_TEXT(id, text) assert(strcmp(devchan_status_str(id), text) == 0);
    DEVCHAN_STATUS_LIST(CHECK_TEXT)
#undef CHECK_TEXT
    assert(strcmp(devchan_status_str(DEVCHAN_STATUS_COUNT), "unknown status") == 0);

    puts("test_devchan: all checks passed");
    return 0;
}

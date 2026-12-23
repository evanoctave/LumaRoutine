/* On a microcontroller the two pointers would be peripheral addresses. Here
 * ordinary volatile objects stand in for the registers. */
#include <inttypes.h>
#include <stdio.h>

#include "devchan.h"

static volatile uint32_t fake_status;
static volatile uint32_t fake_data;

static const devchan_config_t config = {
    .status = &fake_status,
    .data = &fake_data,
    .limit = 3000u,
    .spin_limit = 1000u,
};

static void show(devchan_t *ch)
{
    uint16_t sample = 0;
    const devchan_status_t st = devchan_read(ch, &sample);
    printf("status=%d (%s), sample=%u\n", (int)st, devchan_status_str(st),
           (unsigned)sample);
}

int main(void)
{
    devchan_t *ch = NULL;
    const devchan_status_t st = devchan_open(&ch, &config);
    if (st != DEVCHAN_OK) {
        fprintf(stderr, "open: %s\n", devchan_status_str(st));
        return 1;
    }
    show(ch); /* READY not set yet */
    fake_data = 1234u;
    fake_status = DEVCHAN_READY;
    show(ch);
    fake_data = 4000u;
    show(ch);
    printf("samples read: %" PRIu32 "\n", devchan_samples(ch));
    return 0;
}

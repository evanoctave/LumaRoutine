/* Exercise 7: input-capture period meter, 16-bit counter at 1 MHz. Host-testable logic. */
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#define STALE_OVERFLOWS 31u   /* 31 * 65.536 ms = 2.03 s */

typedef struct {
    uint32_t overflows;     /* update events counted so far           */
    uint32_t quiet;         /* update events since the last edge      */
    uint64_t last;          /* timestamp of the previous edge         */
    bool have_last;
} meter_t;

/* Call for every update event, AFTER handling a capture pending in the same interrupt. */
static void meter_overflow(meter_t *m)
{
    m->overflows++;
    if (m->quiet < STALE_OVERFLOWS && ++m->quiet == STALE_OVERFLOWS) {
        m->have_last = false;           /* signal lost: next edge only restarts */
    }
}

static bool meter_capture(meter_t *m, uint16_t ccr, bool uif_pending, uint64_t *period)
{
    uint32_t ov = m->overflows;
    if (uif_pending && ccr < 0x8000u) {
        ov++;                           /* the wrap preceded the edge */
    }
    uint64_t stamp = ((uint64_t)ov << 16) | ccr;
    bool ok = m->have_last;
    if (ok) {
        /* 48-bit stamps wrap after 8.9 years at 1 MHz; mask so one wrap is harmless. */
        *period = (stamp - m->last) & 0xFFFFFFFFFFFFu;
    }
    m->last = stamp;
    m->have_last = true;
    m->quiet = 0u;
    return ok;
}

int main(void)
{
    meter_t m = {0};
    uint64_t p = 0;

    assert(!meter_capture(&m, 100u, false, &p));
    assert(meter_capture(&m, 1100u, false, &p) && p == 1000u);

    meter_overflow(&m);
    meter_overflow(&m);                                   /* several wraps */
    assert(meter_capture(&m, 50u, false, &p) && p == 2u * 65536u + 50u - 1100u);

    /* edge after the wrap, both pending: handler order is capture, then overflow */
    assert(meter_capture(&m, 3u, true, &p) && p == 65536u + 3u - 50u);
    meter_overflow(&m);
    /* edge before the wrap, both pending */
    assert(meter_capture(&m, 65530u, true, &p) && p == 65530u - 3u);
    meter_overflow(&m);

    for (unsigned i = 0; i < STALE_OVERFLOWS; i++) {
        meter_overflow(&m);
    }
    assert(!meter_capture(&m, 7u, false, &p));            /* no bogus period */
    assert(meter_capture(&m, 1007u, false, &p) && p == 1000u);

    puts("ex07: ok");
    return 0;
}

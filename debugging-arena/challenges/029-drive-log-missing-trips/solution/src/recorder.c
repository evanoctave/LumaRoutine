#include "recorder.h"

static uint16_t checksum(const record_t *rec)
{
    uint32_t s = 0x5A5Au;
    s = s * 31u + rec->num;
    s = s * 31u + (uint16_t)rec->a;
    s = s * 31u + (uint16_t)rec->b;
    s = s * 31u + rec->type;
    s = s * 31u + rec->code;
    return (uint16_t)(s ^ (s >> 16));
}

bool rec_intact(const record_t *rec)
{
    return rec->check == checksum(rec);
}

void rec_init(recorder_t *r)
{
    evring_init(&r->ring);
    r->sample_num = 0u;
    atomic_init(&r->dropped, 0u);
    pthread_mutex_init(&r->producers, NULL);
}

/* Seal a record and queue it. A full ring loses the newest record and counts it: the control
 * loop must never wait for storage. */
static int append(recorder_t *r, record_t *rec)
{
    rec->check = checksum(rec);

    /* The ring takes one producer at a time, and records come from the control thread and
     * from whichever thread changes a fault. */
    pthread_mutex_lock(&r->producers);
    bool queued = evring_push(&r->ring, rec);
    pthread_mutex_unlock(&r->producers);

    if (!queued) {
        atomic_fetch_add_explicit(&r->dropped, 1u, memory_order_relaxed);
        return -1;
    }
    return 0;
}

int rec_sample(recorder_t *r, int16_t rpm, int16_t milliamp)
{
    record_t rec = { .num = ++r->sample_num, .a = rpm, .b = milliamp, .type = REC_SAMPLE };
    return append(r, &rec);
}

void rec_on_fault(void *ctx, const fault_event_t *ev)
{
    record_t rec = { .num = ev->num, .type = REC_FAULT, .code = (uint8_t)ev->code,
                     .a = ev->active ? 1 : 0 };
    (void)append(ctx, &rec);
}

size_t rec_drain(recorder_t *r, record_fn fn, void *ctx)
{
    record_t rec;
    size_t n = 0u;

    while (n < EVRING_SLOTS && evring_pop(&r->ring, &rec)) {
        fn(ctx, &rec);
        n++;
    }
    return n;
}

unsigned rec_dropped(recorder_t *r)
{
    return atomic_load_explicit(&r->dropped, memory_order_relaxed);
}

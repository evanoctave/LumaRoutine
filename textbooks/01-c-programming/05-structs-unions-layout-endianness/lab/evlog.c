/* Starter: builds cleanly and fails its tests. Replace the three bodies. */
#include <evlog.h>

size_t ev_encode(const struct event *e, uint8_t *out, size_t cap)
{
    /* TODO(lab) */
    (void)e;
    (void)out;
    (void)cap;
    return 0;
}

enum ev_status ev_decode(const uint8_t *in, size_t len, struct event *out, size_t *used)
{
    /* TODO(lab) */
    (void)in;
    (void)len;
    (void)out;
    *used = 0;
    return EV_CORRUPT;
}

size_t ev_scan(const uint8_t *log, size_t len, struct ev_index_entry *idx, size_t max)
{
    /* TODO(lab) */
    (void)log;
    (void)len;
    (void)idx;
    (void)max;
    return 0;
}

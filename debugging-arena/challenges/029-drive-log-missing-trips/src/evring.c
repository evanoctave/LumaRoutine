#include "evring.h"

#include <string.h>

void evring_init(evring_t *r)
{
    memset(r->slot, 0, sizeof r->slot);
    atomic_init(&r->head, 0u);
    atomic_init(&r->tail, 0u);
    r->tail_cache = 0u;
    r->head_cache = 0u;
    r->high_water = 0u;
}

bool evring_push(evring_t *r, const record_t *rec)
{
    size_t head = atomic_load_explicit(&r->head, memory_order_relaxed);

    if (head - r->tail_cache >= EVRING_SLOTS) {
        r->tail_cache = atomic_load_explicit(&r->tail, memory_order_acquire);
        if (head - r->tail_cache >= EVRING_SLOTS) {
            return false;
        }
    }
    r->slot[head % EVRING_SLOTS] = *rec;
    if (head + 1u - r->tail_cache > r->high_water) {
        r->high_water = head + 1u - r->tail_cache;
    }
    /* release: the consumer that sees the new head also sees the record */
    atomic_store_explicit(&r->head, head + 1u, memory_order_release);
    return true;
}

bool evring_pop(evring_t *r, record_t *out)
{
    size_t tail = atomic_load_explicit(&r->tail, memory_order_relaxed);

    if (tail == r->head_cache) {
        r->head_cache = atomic_load_explicit(&r->head, memory_order_acquire);
        if (tail == r->head_cache) {
            return false;
        }
    }
    *out = r->slot[tail % EVRING_SLOTS];
    /* release: the producer may reuse the slot only after we have copied it */
    atomic_store_explicit(&r->tail, tail + 1u, memory_order_release);
    return true;
}

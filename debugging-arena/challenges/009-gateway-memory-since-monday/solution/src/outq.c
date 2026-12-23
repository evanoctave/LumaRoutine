/**
 * @file outq.c
 * @brief Bounded per-client queue (see outq.h).
 */
#include "outq.h"

#include <string.h>

#include "memtrack.h"

static size_t position(const outq_t *q, size_t nth)
{
    return (q->head + nth) % q->depth;
}

int outq_init(outq_t *q, size_t depth, bool latest_only)
{
    memset(q, 0, sizeof *q);
    q->slot = mt_calloc(depth, sizeof *q->slot);
    if (q->slot == NULL) {
        return -1;
    }
    q->depth = depth;
    q->latest_only = latest_only;
    return 0;
}

void outq_destroy(outq_t *q)
{
    while (q->count != 0) {
        outq_pop(q);
    }
    mt_free(q->slot);
    q->slot = NULL;
}

/* Slot that holds a value of the same topic, or NULL. */
static msg_t **find_topic(const outq_t *q, const msg_t *msg)
{
    for (size_t i = 0; i < q->count; i++) {
        msg_t **slot = &q->slot[position(q, i)];
        if ((*slot)->topic_len == msg->topic_len &&
            memcmp((*slot)->data, msg->data, msg->topic_len) == 0) {
            return slot;
        }
    }
    return NULL;
}

outq_result_t outq_offer(outq_t *q, msg_t *msg)
{
    if (q->latest_only) {
        msg_t **slot = find_topic(q, msg);
        if (slot != NULL) {
            msg_unref(*slot);
            *slot = msg;
            return OUTQ_REPLACED;
        }
    } else if (q->count != 0 && q->slot[position(q, q->count - 1)] == msg) {
        /* Not queued a second time, but this offer still brought a reference with it, and
         * the queue owns it now (see outq.h): give it back. */
        msg_unref(msg);
        return OUTQ_DUPLICATE;
    }

    outq_result_t result = OUTQ_QUEUED;
    if (q->count == q->depth) {
        outq_pop(q);
        q->dropped++;
        result = OUTQ_EVICTED;
    }
    q->slot[position(q, q->count)] = msg;
    q->count++;
    return result;
}

msg_t *outq_peek(const outq_t *q)
{
    return q->count != 0 ? q->slot[q->head] : NULL;
}

void outq_pop(outq_t *q)
{
    if (q->count == 0) {
        return;
    }
    msg_unref(q->slot[q->head]);
    q->slot[q->head] = NULL;
    q->head = (q->head + 1) % q->depth;
    q->count--;
}

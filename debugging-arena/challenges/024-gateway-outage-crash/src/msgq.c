#include "msgq.h"

#include <string.h>

static void discard(msgq_t *q, msg_t *m)
{
    q->dropped++;
    msg_unref(m);
}

void msgq_init(msgq_t *q, size_t capacity)
{
    memset(q, 0, sizeof *q);
    if (capacity == 0) {
        capacity = 1;
    }
    q->capacity = capacity < MSGQ_MAX ? capacity : MSGQ_MAX;
}

void msgq_push(msgq_t *q, msg_t *m)
{
    if (q->count == q->capacity) {
        discard(q, msgq_pop(q));
    }
    q->slot[(q->head + q->count) % q->capacity] = msg_ref(m);
    q->count++;
}

msg_t *msgq_pop(msgq_t *q)
{
    if (q->count == 0) {
        return NULL;
    }
    msg_t *m = q->slot[q->head];
    q->slot[q->head] = NULL;
    q->head = (q->head + 1) % q->capacity;
    q->count--;
    return m;
}

bool msgq_unpop(msgq_t *q, msg_t *m)
{
    if (q->count == q->capacity) {
        /* what comes back is older than everything queued, so it is the one to go */
        discard(q, m);
        return false;
    }
    q->head = (q->head + q->capacity - 1) % q->capacity;
    q->slot[q->head] = m;
    q->count++;
    return true;
}

void msgq_clear(msgq_t *q)
{
    msg_t *m;
    while ((m = msgq_pop(q)) != NULL) {
        msg_unref(m);
    }
}

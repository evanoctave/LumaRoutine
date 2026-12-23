/**
 * @file msgq.h
 * @brief Bounded FIFO of messages. When it is full the oldest message is the one that goes.
 */
#ifndef GW_MSGQ_H
#define GW_MSGQ_H

#include <stdbool.h>
#include <stddef.h>

#include "msg.h"

#define MSGQ_MAX 128u

typedef struct {
    msg_t *slot[MSGQ_MAX];
    size_t head;                /**< index of the oldest message */
    size_t count;
    size_t capacity;
    unsigned long dropped;      /**< messages discarded for lack of room */
} msgq_t;

/** @param capacity 1 .. MSGQ_MAX (clamped). */
void msgq_init(msgq_t *q, size_t capacity);

/** Append @p m. The queue takes a reference of its own; the caller keeps theirs. */
void msgq_push(msgq_t *q, msg_t *m);

/** Remove the oldest message; the queue's reference passes to the caller. NULL if empty. */
msg_t *msgq_pop(msgq_t *q);

/**
 * Put a popped message back at the front.
 * The caller's reference is consumed in BOTH cases: the queue keeps it, or releases it.
 * @return false if there was no room for it (it counts as dropped).
 */
bool msgq_unpop(msgq_t *q, msg_t *m);

/** Release everything that is queued. */
void msgq_clear(msgq_t *q);

#endif /* GW_MSGQ_H */

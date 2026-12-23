/**
 * @file outq.h
 * @brief Bounded outbound queue of one client.
 *
 * A full queue discards its oldest message to make room. A "latest only" queue keeps at most
 * one message per topic: a newer value takes the older one's place in line.
 */
#ifndef GW_OUTQ_H
#define GW_OUTQ_H

#include <stdbool.h>
#include <stddef.h>

#include "msg.h"

typedef struct outq {
    msg_t **slot;
    size_t depth;
    size_t head; /**< index of the oldest entry */
    size_t count;
    bool latest_only;
    unsigned long dropped;
} outq_t;

typedef enum {
    OUTQ_QUEUED,    /**< appended */
    OUTQ_REPLACED,  /**< took the place of an older value of the same topic */
    OUTQ_DUPLICATE, /**< this very message is already last in line */
    OUTQ_EVICTED    /**< appended after discarding the oldest entry */
} outq_result_t;

/** @return 0, or -1 when out of memory. @p depth >= 1. */
int outq_init(outq_t *q, size_t depth, bool latest_only);

/** Release every queued message and the queue's storage. */
void outq_destroy(outq_t *q);

/**
 * Offer a message. The queue takes over the reference passed in: the caller must neither use
 * nor release it afterwards, whatever the result.
 */
outq_result_t outq_offer(outq_t *q, msg_t *msg);

/** Oldest message (still owned by the queue), or NULL when empty. */
msg_t *outq_peek(const outq_t *q);

/** Remove the oldest message and release it. No effect when empty. */
void outq_pop(outq_t *q);

#endif /* GW_OUTQ_H */

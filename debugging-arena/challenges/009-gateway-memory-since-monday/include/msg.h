/**
 * @file msg.h
 * @brief A published message, shared between every queue that still has to send it.
 *
 * The bytes are copied once, at publish time. Each holder owns one reference; the block is
 * released when the last reference is given back.
 */
#ifndef GW_MSG_H
#define GW_MSG_H

#include <stddef.h>

typedef struct msg {
    unsigned refs;
    size_t topic_len;
    size_t payload_len;
    char data[]; /**< topic, NUL, payload */
} msg_t;

/** New message holding one reference (the caller's). NULL when out of memory. */
msg_t *msg_create(const char *topic, const void *payload, size_t payload_len);

/** Take one more reference. Returns @p msg. */
msg_t *msg_ref(msg_t *msg);

/** Give one reference back; frees the message when it was the last. NULL is ignored. */
void msg_unref(msg_t *msg);

const char *msg_topic(const msg_t *msg);
const void *msg_payload(const msg_t *msg);

#endif /* GW_MSG_H */

/**
 * @file msg.h
 * @brief Reference-counted telemetry message, shared by every consumer that still needs it.
 */
#ifndef GW_MSG_H
#define GW_MSG_H

#include <stddef.h>
#include <stdint.h>

#define MSG_MAX_PAYLOAD 32u

typedef enum { MSG_SAMPLE, MSG_ALARM } msg_kind_t;

typedef struct msg {
    unsigned refs;              /**< owners; the block is released when this reaches 0 */
    uint32_t seq;               /**< gateway-wide sequence number, starts at 1 */
    uint32_t t_ms;              /**< time of reception */
    uint16_t node;              /**< field node that sent it */
    uint8_t kind;               /**< a msg_kind_t */
    uint8_t len;                /**< payload bytes */
    unsigned char payload[];
} msg_t;

/** New message with one reference, owned by the caller. NULL if @p len is too long or on OOM. */
msg_t *msg_new(uint32_t seq, uint32_t t_ms, uint16_t node, msg_kind_t kind,
               const void *payload, size_t len);

/** Add an owner. @return @p m */
msg_t *msg_ref(msg_t *m);

/** Give up one reference. NULL is ignored. */
void msg_unref(msg_t *m);

#endif /* GW_MSG_H */

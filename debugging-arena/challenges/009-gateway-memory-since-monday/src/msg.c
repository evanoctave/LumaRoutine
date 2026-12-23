/**
 * @file msg.c
 * @brief Shared message blocks (see msg.h).
 */
#include "msg.h"

#include <string.h>

#include "memtrack.h"

msg_t *msg_create(const char *topic, const void *payload, size_t payload_len)
{
    size_t topic_len = strlen(topic);
    msg_t *msg = mt_malloc(sizeof *msg + topic_len + 1 + payload_len);
    if (msg == NULL) {
        return NULL;
    }
    msg->refs = 1;
    msg->topic_len = topic_len;
    msg->payload_len = payload_len;
    memcpy(msg->data, topic, topic_len + 1);
    if (payload_len != 0) {
        memcpy(msg->data + topic_len + 1, payload, payload_len);
    }
    return msg;
}

msg_t *msg_ref(msg_t *msg)
{
    msg->refs++;
    return msg;
}

void msg_unref(msg_t *msg)
{
    if (msg != NULL && --msg->refs == 0) {
        mt_free(msg);
    }
}

const char *msg_topic(const msg_t *msg)
{
    return msg->data;
}

const void *msg_payload(const msg_t *msg)
{
    return msg->data + msg->topic_len + 1;
}

/**
 * @file broker.c
 * @brief Publish/subscribe core (see broker.h).
 */
#include "broker.h"

#include <string.h>

#include "memtrack.h"
#include "msg.h"
#include "outq.h"
#include "topic.h"

typedef struct client {
    bool used;
    outq_t queue;
    char *filter[BROKER_MAX_FILTERS];
} client_t;

struct broker {
    client_t client[BROKER_MAX_CLIENTS];
    msg_t *retained[BROKER_MAX_RETAINED];
};

static client_t *lookup(broker_t *broker, int id)
{
    if (id < 0 || id >= BROKER_MAX_CLIENTS || !broker->client[id].used) {
        return NULL;
    }
    return &broker->client[id];
}

static const client_t *lookup_const(const broker_t *broker, int id)
{
    if (id < 0 || id >= BROKER_MAX_CLIENTS || !broker->client[id].used) {
        return NULL;
    }
    return &broker->client[id];
}

broker_t *broker_create(void)
{
    return mt_calloc(1, sizeof(broker_t));
}

static void release_client(client_t *client)
{
    for (size_t i = 0; i < BROKER_MAX_FILTERS; i++) {
        mt_free(client->filter[i]);
    }
    outq_destroy(&client->queue);
    memset(client, 0, sizeof *client);
}

void broker_destroy(broker_t *broker)
{
    if (broker == NULL) {
        return;
    }
    for (int id = 0; id < BROKER_MAX_CLIENTS; id++) {
        if (broker->client[id].used) {
            release_client(&broker->client[id]);
        }
    }
    for (size_t i = 0; i < BROKER_MAX_RETAINED; i++) {
        msg_unref(broker->retained[i]);
    }
    mt_free(broker);
}

broker_status_t broker_connect(broker_t *broker, const broker_client_opts_t *opts, int *id)
{
    if (opts == NULL || opts->queue_depth == 0 || id == NULL) {
        return BROKER_ERR_ARG;
    }
    for (int i = 0; i < BROKER_MAX_CLIENTS; i++) {
        client_t *client = &broker->client[i];
        if (client->used) {
            continue;
        }
        if (outq_init(&client->queue, opts->queue_depth, opts->latest_only) != 0) {
            return BROKER_ERR_NOMEM;
        }
        client->used = true;
        *id = i;
        return BROKER_OK;
    }
    return BROKER_ERR_FULL;
}

broker_status_t broker_disconnect(broker_t *broker, int id)
{
    client_t *client = lookup(broker, id);
    if (client == NULL) {
        return BROKER_ERR_NOCLIENT;
    }
    release_client(client);
    return BROKER_OK;
}

static void send_retained(broker_t *broker, client_t *client, const char *filter)
{
    for (size_t i = 0; i < BROKER_MAX_RETAINED; i++) {
        msg_t *msg = broker->retained[i];
        if (msg != NULL && topic_matches(filter, msg_topic(msg))) {
            outq_offer(&client->queue, msg_ref(msg));
        }
    }
}

broker_status_t broker_subscribe(broker_t *broker, int id, const char *filter)
{
    client_t *client = lookup(broker, id);
    if (client == NULL) {
        return BROKER_ERR_NOCLIENT;
    }
    if (!topic_filter_valid(filter)) {
        return BROKER_ERR_ARG;
    }
    char **vacant = NULL;
    for (size_t i = 0; i < BROKER_MAX_FILTERS; i++) {
        if (client->filter[i] == NULL) {
            if (vacant == NULL) {
                vacant = &client->filter[i];
            }
        } else if (strcmp(client->filter[i], filter) == 0) {
            return BROKER_OK; /* already subscribed */
        }
    }
    if (vacant == NULL) {
        return BROKER_ERR_FULL;
    }
    *vacant = mt_strdup(filter);
    if (*vacant == NULL) {
        return BROKER_ERR_NOMEM;
    }
    send_retained(broker, client, filter);
    return BROKER_OK;
}

broker_status_t broker_unsubscribe(broker_t *broker, int id, const char *filter)
{
    client_t *client = lookup(broker, id);
    if (client == NULL) {
        return BROKER_ERR_NOCLIENT;
    }
    for (size_t i = 0; i < BROKER_MAX_FILTERS; i++) {
        if (client->filter[i] != NULL && strcmp(client->filter[i], filter) == 0) {
            mt_free(client->filter[i]);
            client->filter[i] = NULL;
            return BROKER_OK;
        }
    }
    return BROKER_ERR_ARG;
}

/* Remember (or forget) the last value of a topic. */
static broker_status_t retain(broker_t *broker, msg_t *msg)
{
    msg_t **vacant = NULL;
    for (size_t i = 0; i < BROKER_MAX_RETAINED; i++) {
        msg_t **slot = &broker->retained[i];
        if (*slot == NULL) {
            if (vacant == NULL) {
                vacant = slot;
            }
        } else if (strcmp(msg_topic(*slot), msg_topic(msg)) == 0) {
            msg_unref(*slot);
            *slot = msg->payload_len != 0 ? msg_ref(msg) : NULL;
            return BROKER_OK;
        }
    }
    if (msg->payload_len == 0) {
        return BROKER_OK;
    }
    if (vacant == NULL) {
        return BROKER_ERR_FULL;
    }
    *vacant = msg_ref(msg);
    return BROKER_OK;
}

static void route(client_t *client, msg_t *msg)
{
    for (size_t i = 0; i < BROKER_MAX_FILTERS; i++) {
        if (client->filter[i] != NULL && topic_matches(client->filter[i], msg_topic(msg))) {
            outq_offer(&client->queue, msg_ref(msg));
        }
    }
}

broker_status_t broker_publish(broker_t *broker, const char *topic, const void *payload,
                               size_t len, bool retain_it)
{
    if (!topic_name_valid(topic) || (payload == NULL && len != 0)) {
        return BROKER_ERR_ARG;
    }
    msg_t *msg = msg_create(topic, payload, len);
    if (msg == NULL) {
        return BROKER_ERR_NOMEM;
    }
    broker_status_t status = retain_it ? retain(broker, msg) : BROKER_OK;
    for (int id = 0; id < BROKER_MAX_CLIENTS; id++) {
        if (broker->client[id].used) {
            route(&broker->client[id], msg);
        }
    }
    msg_unref(msg); /* the publisher's own reference */
    return status;
}

size_t broker_poll(broker_t *broker, int id, broker_send_fn send, void *ctx, size_t max)
{
    client_t *client = lookup(broker, id);
    if (client == NULL) {
        return 0;
    }
    size_t sent = 0;
    while (sent < max) {
        const msg_t *msg = outq_peek(&client->queue);
        if (msg == NULL) {
            break;
        }
        send_status_t status = send(ctx, msg_topic(msg), msg_payload(msg), msg->payload_len);
        if (status == SEND_BUSY) {
            break;
        }
        if (status == SEND_ERROR) {
            release_client(client);
            break;
        }
        outq_pop(&client->queue);
        sent++;
    }
    return sent;
}

size_t broker_pending(const broker_t *broker, int id)
{
    const client_t *client = lookup_const(broker, id);
    return client != NULL ? client->queue.count : 0;
}

unsigned long broker_dropped(const broker_t *broker, int id)
{
    const client_t *client = lookup_const(broker, id);
    return client != NULL ? client->queue.dropped : 0;
}

/**
 * @file broker.h
 * @brief The publish/subscribe core of the plant telemetry gateway.
 *
 * Field drivers publish readings; local clients (historian, panels, dashboards) subscribe
 * with topic filters and are drained by the network loop through broker_poll(). A published
 * message reaches each client once, even when several of the client's filters match it.
 * A new filter is immediately sent the retained messages it matches.
 *
 * Single-threaded: everything is called from the gateway's event loop.
 */
#ifndef GW_BROKER_H
#define GW_BROKER_H

#include <stdbool.h>
#include <stddef.h>

#define BROKER_MAX_CLIENTS 16
#define BROKER_MAX_FILTERS 8
#define BROKER_MAX_RETAINED 32

typedef struct broker broker_t;

typedef enum {
    BROKER_OK = 0,
    BROKER_ERR_ARG,
    BROKER_ERR_FULL,
    BROKER_ERR_NOMEM,
    BROKER_ERR_NOCLIENT
} broker_status_t;

typedef struct broker_client_opts {
    size_t queue_depth;
    bool latest_only; /**< keep only the newest value of each topic while waiting */
} broker_client_opts_t;

typedef enum { SEND_OK, SEND_BUSY, SEND_ERROR } send_status_t;

/** Writes one message to a client's socket. Must not call back into the broker. */
typedef send_status_t (*broker_send_fn)(void *ctx, const char *topic, const void *payload,
                                        size_t len);

broker_t *broker_create(void);
void broker_destroy(broker_t *broker);

broker_status_t broker_connect(broker_t *broker, const broker_client_opts_t *opts, int *id);
broker_status_t broker_disconnect(broker_t *broker, int id);

broker_status_t broker_subscribe(broker_t *broker, int id, const char *filter);
broker_status_t broker_unsubscribe(broker_t *broker, int id, const char *filter);

/** Publish. With @p retain the message is also kept for later subscribers; a retained
 *  publish of length 0 forgets the retained message of that topic. */
broker_status_t broker_publish(broker_t *broker, const char *topic, const void *payload,
                               size_t len, bool retain);

/**
 * Send up to @p max queued messages. SEND_BUSY leaves the message queued for the next call;
 * SEND_ERROR disconnects the client.
 * @return number of messages sent.
 */
size_t broker_poll(broker_t *broker, int id, broker_send_fn send, void *ctx, size_t max);

size_t broker_pending(const broker_t *broker, int id);
unsigned long broker_dropped(const broker_t *broker, int id);

#endif /* GW_BROKER_H */

/**
 * @file uplink.h
 * @brief Stop-and-wait sender for the cellular link: one message in flight, retried until acked.
 */
#ifndef GW_UPLINK_H
#define GW_UPLINK_H

#include <stdint.h>

#include "msgq.h"

#define UPLINK_ACK_TIMEOUT_MS 5000u

/** Start transmitting @p m. Must not block and must not keep the pointer after returning. */
typedef void (*uplink_send_fn)(void *ctx, const msg_t *m);

typedef struct {
    msgq_t backlog;
    msg_t *inflight;            /**< sent, not yet acknowledged; the uplink owns a reference */
    uint32_t deadline_ms;
    uplink_send_fn send;
    void *ctx;
    unsigned long delivered;
    unsigned long timeouts;
    unsigned long displaced;    /**< retries abandoned because newer data had filled the backlog */
} uplink_t;

void uplink_init(uplink_t *u, size_t backlog, uplink_send_fn send, void *ctx);

/** Queue a message for transmission (takes its own reference). */
void uplink_submit(uplink_t *u, msg_t *m);

/** Expire the ack timer and start the next transmission if the link is idle. */
void uplink_tick(uplink_t *u, uint32_t now_ms);

/** The far end confirmed @p seq. Stale or unknown numbers are ignored. */
void uplink_ack(uplink_t *u, uint32_t seq);

void uplink_close(uplink_t *u);

#endif /* GW_UPLINK_H */

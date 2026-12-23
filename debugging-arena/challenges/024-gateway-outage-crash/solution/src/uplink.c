#include "uplink.h"

#include <string.h>

void uplink_init(uplink_t *u, size_t backlog, uplink_send_fn send, void *ctx)
{
    memset(u, 0, sizeof *u);
    msgq_init(&u->backlog, backlog);
    u->send = send;
    u->ctx = ctx;
}

void uplink_submit(uplink_t *u, msg_t *m)
{
    msgq_push(&u->backlog, m);
}

static void on_timeout(uplink_t *u)
{
    u->timeouts++;
    /* retry: the message goes back to the front so that order is preserved */
    if (!msgq_unpop(&u->backlog, u->inflight)) {
        u->displaced++;         /* msgq_unpop has already released our reference */
    }
    u->inflight = NULL;
}

void uplink_tick(uplink_t *u, uint32_t now_ms)
{
    /* signed difference: correct across the 49-day wrap of the millisecond counter */
    if (u->inflight != NULL && (int32_t)(now_ms - u->deadline_ms) >= 0) {
        on_timeout(u);
    }
    if (u->inflight == NULL) {
        u->inflight = msgq_pop(&u->backlog);
        if (u->inflight != NULL) {
            u->deadline_ms = now_ms + UPLINK_ACK_TIMEOUT_MS;
            u->send(u->ctx, u->inflight);
        }
    }
}

void uplink_ack(uplink_t *u, uint32_t seq)
{
    if (u->inflight == NULL || u->inflight->seq != seq) {
        return;
    }
    u->delivered++;
    msg_unref(u->inflight);
    u->inflight = NULL;
}

void uplink_close(uplink_t *u)
{
    msg_unref(u->inflight);
    u->inflight = NULL;
    msgq_clear(&u->backlog);
}

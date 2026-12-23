/* Outbound frame queue. API contract: include/uplink.h. */
#include "uplink.h"
#include "session.h"

#include <pthread.h>
#include <string.h>

static pthread_mutex_t u_lock = PTHREAD_MUTEX_INITIALIZER;
static uplink_frame_t  u_queue[UPLINK_QUEUE_LEN];   /* ring buffer */
static unsigned        u_head;                      /* index of the oldest frame */
static unsigned        u_count;
static uplink_send_fn  u_send;
static void           *u_send_ctx;
static uplink_stats_t  u_stats;

void uplink_init(uplink_send_fn send, void *ctx)
{
    pthread_mutex_lock(&u_lock);
    u_head = 0u;
    u_count = 0u;
    u_send = send;
    u_send_ctx = ctx;
    memset(&u_stats, 0, sizeof u_stats);
    pthread_mutex_unlock(&u_lock);
}

int uplink_enqueue(int sid, uint32_t seq, const void *data, size_t len)
{
    int rc = UPLINK_OK;

    if (len > UPLINK_MAX_PAYLOAD || (data == NULL && len != 0u)) {
        return UPLINK_E_ARG;
    }
    pthread_mutex_lock(&u_lock);
    if (u_count == UPLINK_QUEUE_LEN) {
        rc = UPLINK_E_FULL;
    } else {
        uplink_frame_t *f = &u_queue[(u_head + u_count) % UPLINK_QUEUE_LEN];
        f->sid = sid;
        f->seq = seq;
        f->len = (uint8_t)len;
        if (len != 0u) {
            memcpy(f->data, data, len);
        }
        u_count++;
        u_stats.enqueued++;
    }
    pthread_mutex_unlock(&u_lock);
    return rc;
}

int uplink_pump(void)
{
    int      rc = 0;
    int      sid = -1;
    uint32_t seq = 0u;

    pthread_mutex_lock(&u_lock);
    if (u_count != 0u && u_send != NULL) {
        const uplink_frame_t *f = &u_queue[u_head];

        /* The lock also keeps two pumps from using the transport at the same time. */
        if (u_send(u_send_ctx, f) == 0) {
            sid = f->sid;
            seq = f->seq;
            u_head = (u_head + 1u) % UPLINK_QUEUE_LEN;
            u_count--;
            u_stats.sent++;
            rc = 1;
        } else {
            u_stats.send_errors++;
            rc = UPLINK_E_SEND;
        }
    }
    pthread_mutex_unlock(&u_lock);

    /* Lock order is session table before queue (session_close() holds the first while it
     * takes the second), so the session module must not be entered while u_lock is held. */
    if (rc == 1) {
        (void)session_note_delivered(sid, seq);
    }
    return rc;
}

unsigned uplink_drop_session(int sid)
{
    unsigned kept = 0u;
    unsigned dropped = 0u;

    pthread_mutex_lock(&u_lock);
    /* Compact the ring in place: walk it oldest to newest and keep the other sessions. */
    for (unsigned i = 0; i < u_count; i++) {
        const unsigned src = (u_head + i) % UPLINK_QUEUE_LEN;
        if (u_queue[src].sid == sid) {
            dropped++;
        } else {
            const unsigned dst = (u_head + kept) % UPLINK_QUEUE_LEN;
            if (dst != src) {
                u_queue[dst] = u_queue[src];
            }
            kept++;
        }
    }
    u_count = kept;
    u_stats.dropped += dropped;
    pthread_mutex_unlock(&u_lock);
    return dropped;
}

void uplink_get_stats(uplink_stats_t *out)
{
    if (out == NULL) {
        return;
    }
    pthread_mutex_lock(&u_lock);
    *out = u_stats;
    out->pending = u_count;
    pthread_mutex_unlock(&u_lock);
}

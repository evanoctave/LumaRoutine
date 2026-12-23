/* Calibration table writer. API contract: include/pusher.h.
 *
 * Flow control is a window: the sending side blocks while PUSH_WINDOW blocks are
 * unanswered, and once more at the end until the last reply is in.
 */
#include "pusher.h"

static void emit(pusher_t *p, push_event_t ev)
{
    if (p->event != NULL) {
        p->event(p->event_ctx, ev, atomic_load(&p->in_flight));
    }
}

int pusher_init(pusher_t *p, push_send_fn send, void *send_ctx,
                push_event_fn event, void *event_ctx)
{
    if (p == NULL || send == NULL) {
        return PUSH_E_ARG;
    }
    pthread_mutex_init(&p->mu, NULL);
    pthread_cond_init(&p->replied, NULL);
    atomic_init(&p->in_flight, 0u);
    atomic_init(&p->rejected, 0u);
    atomic_init(&p->acked_total, 0u);
    p->send = send;
    p->send_ctx = send_ctx;
    p->event = event;
    p->event_ctx = event_ctx;
    return PUSH_OK;
}

void pusher_destroy(pusher_t *p)
{
    pthread_cond_destroy(&p->replied);
    pthread_mutex_destroy(&p->mu);
}

/* Block until fewer than `limit` blocks are unanswered. */
static void wait_below(pusher_t *p, unsigned limit, push_event_t why)
{
    pthread_mutex_lock(&p->mu);
    while (atomic_load(&p->in_flight) >= limit) {
        emit(p, why);
        pthread_cond_wait(&p->replied, &p->mu);
    }
    pthread_mutex_unlock(&p->mu);
}

static int send_block(pusher_t *p, unsigned block, const uint8_t *data, size_t len)
{
    /* Count the block before sending it: the reply can overtake the return of send(). */
    atomic_fetch_add(&p->in_flight, 1u);
    if (p->send(p->send_ctx, block, data, len) != 0) {
        atomic_fetch_sub(&p->in_flight, 1u);
        return PUSH_E_LINK;
    }
    return PUSH_OK;
}

int pusher_push(pusher_t *p, const uint8_t *table, size_t len)
{
    int rc = PUSH_OK;

    if (p == NULL || table == NULL || len == 0u || len > PUSH_MAX_TABLE) {
        return PUSH_E_ARG;
    }
    atomic_store(&p->rejected, 0u);

    unsigned block = 0u;
    for (size_t off = 0u; off < len && rc == PUSH_OK; off += PUSH_BLOCK_SIZE, block++) {
        const size_t n = (len - off < PUSH_BLOCK_SIZE) ? len - off : PUSH_BLOCK_SIZE;

        wait_below(p, PUSH_WINDOW, PUSH_EV_WINDOW_FULL);
        if (atomic_load(&p->rejected) != 0u) {
            break;                      /* no point in sending the rest */
        }
        rc = send_block(p, block, table + off, n);
    }

    /* Whatever happened, collect the outstanding replies so that none of them is
     * mistaken for a reply to the next push. */
    wait_below(p, 1u, PUSH_EV_DRAINING);
    if (rc == PUSH_OK && atomic_load(&p->rejected) != 0u) {
        rc = PUSH_E_REJECTED;
    }
    emit(p, PUSH_EV_DONE);
    return rc;
}

/* Runs on the receive thread. It must stay short so that the UART buffer does not
 * overflow: the mutex is only ever held for a few instructions on the sending side.
 *
 * The counter that wait_below() tests has to change under the same mutex, otherwise the
 * change and the signal can both fall between the sender's test and its wait. */
void pusher_on_reply(pusher_t *p, unsigned block, int status)
{
    (void)block;
    pthread_mutex_lock(&p->mu);
    if (status != 0) {
        atomic_fetch_add(&p->rejected, 1u);
    } else {
        atomic_fetch_add(&p->acked_total, 1u);
    }
    atomic_fetch_sub(&p->in_flight, 1u);
    pthread_cond_signal(&p->replied);
    pthread_mutex_unlock(&p->mu);
}

unsigned pusher_acked_total(pusher_t *p)
{
    return atomic_load(&p->acked_total);
}

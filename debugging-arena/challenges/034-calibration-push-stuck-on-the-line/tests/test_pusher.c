/* Tests for the calibration pusher. Do not edit: `make test` must pass with this file
 * unchanged.
 *
 * In the first two tests the module answers nothing until the pusher announces that it is
 * about to block; then a receive thread delivers every outstanding reply while the pusher
 * is still inside the event callback (or as soon as the pusher lets it).
 */
#include "module_sim.h"
#include "pusher.h"
#include "harness.h"

#include <stdlib.h>

#define MAX_BLOCKS  128u
#define MAX_REPLIERS 16u

typedef struct {
    pusher_t       *p;
    pthread_mutex_t mu;
    unsigned        sent[MAX_BLOCKS];       /* block numbers in send order */
    unsigned        nsent;
    unsigned        nanswered;              /* prefix of sent[] handed to a replier */
    int             reject_block;           /* -1: none */
    push_event_t    trigger;                /* which announcement releases the replies */
    unsigned        triggers_seen;
    pthread_t       repliers[MAX_REPLIERS];
    unsigned        nrepliers;
    uint8_t         image[PUSH_MAX_TABLE];
} bench_t;

typedef struct {
    bench_t *b;
    unsigned from, to;
    gate_t   done;
} batch_t;

static batch_t g_batch[MAX_REPLIERS];

static int bench_send(void *ctx, unsigned block, const uint8_t *data, size_t len)
{
    bench_t *b = ctx;

    pthread_mutex_lock(&b->mu);
    if (b->nsent < MAX_BLOCKS) {
        b->sent[b->nsent++] = block;
        memcpy(b->image + (size_t)block * PUSH_BLOCK_SIZE, data, len);
    }
    pthread_mutex_unlock(&b->mu);
    return 0;
}

static void *replier_main(void *arg)
{
    batch_t *bt = arg;
    for (unsigned i = bt->from; i < bt->to; i++) {
        const unsigned block = bt->b->sent[i];
        pusher_on_reply(bt->b->p, block, (int)block == bt->b->reject_block);
    }
    gate_open(&bt->done);
    return NULL;
}

/* Start a receive thread for everything sent and not yet answered. */
static batch_t *release_replies(bench_t *b)
{
    pthread_mutex_lock(&b->mu);
    const unsigned from = b->nanswered, to = b->nsent;
    b->nanswered = to;
    pthread_mutex_unlock(&b->mu);
    if (from == to || b->nrepliers == MAX_REPLIERS) {
        return NULL;
    }
    batch_t *bt = &g_batch[b->nrepliers];
    bt->b = b;
    bt->from = from;
    bt->to = to;
    pthread_mutex_init(&bt->done.mu, NULL);
    pthread_cond_init(&bt->done.cv, NULL);
    bt->done.open = 0;
    CHECK(pthread_create(&b->repliers[b->nrepliers], NULL, replier_main, bt) == 0);
    b->nrepliers++;
    return bt;
}

static void bench_event(void *ctx, push_event_t ev, unsigned in_flight)
{
    bench_t *b = ctx;

    (void)in_flight;
    /* The other kind of wait is answered too, so that a test reaches its own trigger. */
    if (ev == PUSH_EV_DONE) {
        return;
    }
    if (ev == b->trigger) {
        b->triggers_seen++;
    }
    batch_t *bt = release_replies(b);
    if (bt != NULL && ev == b->trigger) {
        (void)gate_wait(&bt->done, 200);    /* bounded: the callback never hangs */
    } else if (bt != NULL) {
        h_sleep_ms(1);
    }
}

typedef struct {
    pusher_t      *p;
    const uint8_t *table;
    size_t         len;
    int            rc;
    gate_t         done;
} job_t;

static void *push_main(void *arg)
{
    job_t *j = arg;
    j->rc = pusher_push(j->p, j->table, j->len);
    gate_open(&j->done);
    return NULL;
}

/* Run one push with the replies held back until `trigger`; ends the run if it hangs. */
static int choreographed_push(bench_t *b, const uint8_t *table, size_t len, const char *when)
{
    pthread_t t;
    job_t     job = { b->p, table, len, 99, GATE_INITIALIZER };

    CHECK(pthread_create(&t, NULL, push_main, &job) == 0);
    if (!gate_wait(&job.done, 2500)) {
        printf("  FAIL: pusher_push() has not returned 2.5 s after the replies that arrived\n"
               "        %s. Every block sent has been answered: %u of %u.\n",
               when, pusher_acked_total(b->p), b->nsent);
        printf("\nFAILED: a push never finishes\n");
        fflush(stdout);
        _exit(1);
    }
    pthread_join(t, NULL);
    for (unsigned i = 0; i < b->nrepliers; i++) {
        pthread_join(b->repliers[i], NULL);
    }
    b->nrepliers = 0;
    return job.rc;
}

static void bench_start(bench_t *b, pusher_t *p, push_event_t trigger)
{
    memset(b, 0, sizeof *b);
    pthread_mutex_init(&b->mu, NULL);
    b->p = p;
    b->reject_block = -1;
    b->trigger = trigger;
    CHECK(pusher_init(p, bench_send, b, bench_event, b) == PUSH_OK);
}

static uint8_t g_table[PUSH_MAX_TABLE];

static void test_replies_at_full_window(void)
{
    static bench_t b;
    pusher_t       p;

    h_begin("replies arrive while the pusher is about to wait for a free slot");
    bench_start(&b, &p, PUSH_EV_WINDOW_FULL);
    CHECK(choreographed_push(&b, g_table, 250, "as the window filled") == PUSH_OK);
    CHECK(b.triggers_seen >= 1u);           /* the pusher announces that it will block */
    CHECK(b.nsent == 8u && pusher_acked_total(&p) == 8u);
    CHECK(memcmp(b.image, g_table, 250) == 0);
    pusher_destroy(&p);
    h_end();
}

static void test_replies_while_draining(void)
{
    static bench_t b;
    pusher_t       p;

    h_begin("replies arrive while the pusher is about to wait for the last ones");
    bench_start(&b, &p, PUSH_EV_DRAINING);
    CHECK(choreographed_push(&b, g_table, 96, "after the last block") == PUSH_OK);
    CHECK(b.triggers_seen >= 1u);
    CHECK(b.nsent == 3u && pusher_acked_total(&p) == 3u);
    pusher_destroy(&p);
    h_end();
}

static void test_rejection(void)
{
    static bench_t b;
    pusher_t       p;

    h_begin("a rejected block is reported and the next push starts clean");
    bench_start(&b, &p, PUSH_EV_DRAINING);
    b.reject_block = 1;
    CHECK(choreographed_push(&b, g_table, 96, "with one rejection") == PUSH_E_REJECTED);
    CHECK(pusher_acked_total(&p) == 2u);
    b.reject_block = -1;
    b.nsent = b.nanswered = 0u;
    CHECK(choreographed_push(&b, g_table, 96, "on the second push") == PUSH_OK);
    CHECK(pusher_acked_total(&p) == 5u);
    pusher_destroy(&p);
    h_end();
}

static void test_against_module(void)
{
    pusher_t     p;
    module_sim_t m;
    unsigned     blocks = 0u;

    h_begin("300 tables of different sizes against the simulated module");
    CHECK(pusher_init(&p, module_sim_send, &m, NULL, NULL) == PUSH_OK);
    CHECK(module_sim_start(&m, &p, 1u) == 0);
    for (unsigned i = 0; i < 300u; i++) {
        const size_t len = 1u + (i * 37u) % 512u;
        CHECK(pusher_push(&p, g_table, len) == PUSH_OK);
        blocks += (unsigned)((len + PUSH_BLOCK_SIZE - 1u) / PUSH_BLOCK_SIZE);
    }
    CHECK(pusher_acked_total(&p) == blocks);
    module_sim_stop(&m);
    pusher_destroy(&p);
    h_end();
}

int main(void)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    h_watchdog(9);
    for (unsigned i = 0; i < PUSH_MAX_TABLE; i++) {
        g_table[i] = (uint8_t)(i * 13u + 1u);
    }
    test_replies_at_full_window();
    test_replies_while_draining();
    test_rejection();
    test_against_module();
    return h_finish();
}

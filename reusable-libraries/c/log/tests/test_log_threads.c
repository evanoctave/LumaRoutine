/**
 * @file test_log_threads.c
 * @brief Several producer threads and one flusher sharing a logger with a mutex lock. Run it
 *        under ThreadSanitizer with `make TSAN=1 test`. No assertion depends on scheduling: only
 *        on conservation (delivered + dropped == logged) and per-producer ordering.
 */
#include <pthread.h>
#include <stdio.h>

#include "eos/log.h"
#include "utest.h"

#define PRODUCERS 4
#define PER_PRODUCER 2000u

struct shared {
    eos_log_t log;
    pthread_mutex_t mutex;
    unsigned delivered;          /* written by sinks only: one flusher, or under the lock */
    unsigned last[PRODUCERS];    /* highest sequence number seen per producer */
    unsigned misordered;
    unsigned done;               /* producers finished, guarded by done_mutex */
    pthread_mutex_t done_mutex;
};

struct producer {
    struct shared *s;
    unsigned id;
};

static void take(void *ctx)
{
    (void)pthread_mutex_lock(ctx);
}

static void give(void *ctx)
{
    (void)pthread_mutex_unlock(ctx);
}

static void checking_sink(const eos_log_record_t *rec, void *ctx)
{
    struct shared *s = ctx;
    unsigned id = 0;
    unsigned seq = 0;
    if (sscanf(rec->msg, "%u %u", &id, &seq) != 2 || id >= PRODUCERS) {
        return; /* the drop notice */
    }
    s->misordered += (seq <= s->last[id]);
    s->last[id] = seq;
    s->delivered++;
}

static void *produce(void *arg)
{
    const struct producer *p = arg;
    for (unsigned i = 1; i <= PER_PRODUCER; i++) {
        EOS_LOG_INFO_TO(&p->s->log, "thr", "%u %u", p->id, i);
    }
    take(&p->s->done_mutex);
    p->s->done++;
    give(&p->s->done_mutex);
    return NULL;
}

static unsigned producers_done(struct shared *s)
{
    take(&s->done_mutex);
    const unsigned n = s->done;
    give(&s->done_mutex);
    return n;
}

static void run(eos_log_record_t *ring, size_t capacity)
{
    static struct shared s;
    pthread_t threads[PRODUCERS];
    struct producer producers[PRODUCERS];

    s = (struct shared){.mutex = PTHREAD_MUTEX_INITIALIZER,
                        .done_mutex = PTHREAD_MUTEX_INITIALIZER};
    ASSERT_EQ_INT(EOS_OK, eos_log_init(&s.log));
    ASSERT_EQ_INT(EOS_OK, eos_log_set_lock(&s.log, take, give, &s.mutex));
    ASSERT_EQ_INT(EOS_OK, eos_log_add_sink(&s.log, checking_sink, &s, EOS_LOG_LEVEL_TRACE));
    ASSERT_EQ_INT(EOS_OK, eos_log_set_deferred(&s.log, ring, capacity));

    for (unsigned i = 0; i < PRODUCERS; i++) {
        producers[i] = (struct producer){&s, i};
        ASSERT_EQ_INT(0, pthread_create(&threads[i], NULL, produce, &producers[i]));
    }
    while (producers_done(&s) < PRODUCERS) { /* this thread is the only flusher */
        (void)eos_log_flush(&s.log, EOS_LOG_FLUSH_ALL);
    }
    for (unsigned i = 0; i < PRODUCERS; i++) {
        ASSERT_EQ_INT(0, pthread_join(threads[i], NULL));
    }
    (void)eos_log_flush(&s.log, EOS_LOG_FLUSH_ALL);

    EXPECT_EQ_UINT(0, eos_log_pending(&s.log));
    EXPECT_EQ_UINT(PRODUCERS * PER_PRODUCER, s.delivered + eos_log_dropped(&s.log));
    EXPECT_EQ_UINT(0, s.misordered);
}

TEST(deferred_many_producers_one_flusher)
{
    static eos_log_record_t ring[32];
    run(ring, 32);
}

TEST(immediate_mode_with_mutex_loses_nothing)
{
    run(NULL, 0);
}

int main(void)
{
    RUN_TEST(deferred_many_producers_one_flusher);
    RUN_TEST(immediate_mode_with_mutex_loses_nothing);
    return UTEST_REPORT();
}

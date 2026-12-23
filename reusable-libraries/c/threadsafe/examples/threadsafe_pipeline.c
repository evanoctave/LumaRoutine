/**
 * @file threadsafe_pipeline.c
 * @brief A three-stage pipeline that uses all three structures of the library:
 *
 *   sampler thread --(SPSC ring)--> filter thread --(blocking queue)--> 2 logger threads
 *
 *  - sampler -> filter is one producer and one consumer that must never block the sampler
 *    (think: an interrupt handler or a real-time thread): the lock-free SPSC ring.
 *  - filter -> loggers has several consumers that should sleep while there is no work: the
 *    blocking queue. close() is the shutdown signal; the loggers drain what is left and exit.
 *  - every stage bumps shared statistics counters without a lock.
 *
 * The numbers printed depend on scheduling: the ring is sized for four bursts, so on an idle
 * machine nothing is dropped, and on a loaded one the "dropped" counter shows what was lost.
 * What never varies is the bookkeeping checked at the end.
 *
 * Run: ./build/threadsafe_pipeline
 */
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>

#include "eos/osal.h"
#include "eos/threadsafe.h"

enum { SAMPLES = 200, BURST = 4, RING_SLOTS = 16, QUEUE_SLOTS = 8, LOGGERS = 2 };

enum { STAT_SAMPLED, STAT_DROPPED, STAT_FILTERED, STAT_LOGGED, STAT_RING_HIGH_WATER, STAT_COUNT };

struct sample {
    uint32_t seq;
    int32_t raw;
};

static eos_threadsafe_spsc_t g_ring;
static eos_threadsafe_queue_t g_queue;
static eos_threadsafe_stats_t g_stats;
static atomic_bool g_sampler_done; /* tells the filter that no more samples will come */

static void sampler_thread(void *arg)
{
    (void)arg;
    for (uint32_t seq = 0; seq < (uint32_t)SAMPLES; seq++) {
        const struct sample s = {seq, (int32_t)(seq % 100u) - 50};
        if (eos_threadsafe_spsc_push(&g_ring, &s) == EOS_OK) {
            (void)eos_threadsafe_stats_inc(&g_stats, STAT_SAMPLED);
        } else {
            /* Ring full. A real-time producer must not wait, so the sample is dropped - and
             * counted, so that the loss is visible instead of silent. */
            (void)eos_threadsafe_stats_inc(&g_stats, STAT_DROPPED);
        }
        (void)eos_threadsafe_stats_update_max(&g_stats, STAT_RING_HIGH_WATER,
                                              eos_threadsafe_spsc_count(&g_ring));
        if ((seq % (uint32_t)BURST) == ((uint32_t)BURST - 1u)) {
            eos_osal_sleep_ms(1); /* samples arrive in bursts of BURST, one burst per ms */
        }
    }
    atomic_store(&g_sampler_done, true);
}

static void filter_thread(void *arg)
{
    (void)arg;
    for (;;) {
        struct sample s;
        if (eos_threadsafe_spsc_pop(&g_ring, &s) == EOS_OK) {
            if (s.raw >= 0) { /* the "filter": keep the non-negative readings */
                (void)eos_threadsafe_stats_inc(&g_stats, STAT_FILTERED);
                (void)eos_threadsafe_queue_push(&g_queue, &s, EOS_OSAL_WAIT_FOREVER);
            }
        } else if (atomic_load(&g_sampler_done)) {
            /* Empty AND the sampler says it is done - but it may have pushed its last sample
             * between our pop and our look at the flag. Look once more before leaving. */
            if (eos_threadsafe_spsc_count(&g_ring) == 0u) {
                break;
            }
        } else {
            eos_osal_sleep_ms(1); /* nothing to do: poll again shortly */
        }
    }
    (void)eos_threadsafe_queue_close(&g_queue); /* tell the loggers that nothing more will come */
}

static void logger_thread(void *arg)
{
    (void)arg;
    struct sample s;
    /* The whole consumer protocol: pop until the queue is closed and empty. */
    while (eos_threadsafe_queue_pop(&g_queue, &s, EOS_OSAL_WAIT_FOREVER) == EOS_OK) {
        (void)eos_threadsafe_stats_inc(&g_stats, STAT_LOGGED);
    }
}

int main(void)
{
    static struct sample ring_storage[RING_SLOTS];
    static struct sample queue_storage[QUEUE_SLOTS];
    static eos_threadsafe_stats_cell_t cells[STAT_COUNT];
    eos_osal_thread_t sampler;
    eos_osal_thread_t filter;
    eos_osal_thread_t loggers[LOGGERS];

    if ((eos_threadsafe_spsc_init(&g_ring, ring_storage, sizeof ring_storage,
                                  sizeof ring_storage[0]) != EOS_OK) ||
        (eos_threadsafe_queue_init(&g_queue, queue_storage, sizeof queue_storage,
                                   sizeof queue_storage[0]) != EOS_OK) ||
        (eos_threadsafe_stats_init(&g_stats, cells, STAT_COUNT) != EOS_OK)) {
        fprintf(stderr, "setup failed\n");
        return 1;
    }

    /* Start the pipeline from the back so that every stage finds its consumer ready. */
    for (int i = 0; i < LOGGERS; i++) {
        if (eos_osal_thread_create(&loggers[i], NULL, logger_thread, NULL) != EOS_OK) {
            return 1;
        }
    }
    if ((eos_osal_thread_create(&filter, NULL, filter_thread, NULL) != EOS_OK) ||
        (eos_osal_thread_create(&sampler, NULL, sampler_thread, NULL) != EOS_OK)) {
        return 1;
    }

    (void)eos_osal_thread_join(&sampler);
    (void)eos_osal_thread_join(&filter);
    for (int i = 0; i < LOGGERS; i++) {
        (void)eos_osal_thread_join(&loggers[i]);
    }

    eos_threadsafe_stats_value_t v[STAT_COUNT];
    (void)eos_threadsafe_stats_snapshot(&g_stats, v, STAT_COUNT);
    printf("sampled %llu + dropped %llu = %d produced\n", (unsigned long long)v[STAT_SAMPLED],
           (unsigned long long)v[STAT_DROPPED], SAMPLES);
    printf("passed the filter: %llu, logged: %llu\n", (unsigned long long)v[STAT_FILTERED],
           (unsigned long long)v[STAT_LOGGED]);
    printf("ring high-water mark: %llu of %d slots\n",
           (unsigned long long)v[STAT_RING_HIGH_WATER], RING_SLOTS);

    (void)eos_threadsafe_queue_destroy(&g_queue);
    /* Nothing may be lost between the stages: everything that passed the filter was logged. */
    const int ok = ((v[STAT_SAMPLED] + v[STAT_DROPPED]) == (unsigned)SAMPLES) &&
                   (v[STAT_FILTERED] == v[STAT_LOGGED]);
    return ok ? 0 : 1;
}

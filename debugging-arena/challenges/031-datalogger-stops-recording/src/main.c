/* Greenhouse data logger, host build.
 *
 * Three sampler threads (air temperature, humidity, soil moisture) append a record every
 * two milliseconds; the main thread prints a status line four times a second and stops the
 * logger after three seconds. Sensor values are synthetic.
 *
 *   usage: logger [BUSY_AT]
 *     BUSY_AT  which block write reports "card busy" once (default 60, 0 = never)
 */
#define _POSIX_C_SOURCE 200809L
#include "reclog.h"
#include "storage.h"

#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define SAMPLERS        3
#define SAMPLE_EVERY_MS 2
#define RUN_TIME_MS     3000
#define STATUS_EVERY_MS 250

typedef struct {
    reclog_t   *log;
    uint8_t     sensor_id;
    const char *name;
    unsigned    refused;
} sampler_t;

static atomic_bool g_stop;

static void sleep_ms(long ms)
{
    struct timespec ts = { ms / 1000, (ms % 1000) * 1000000L };
    nanosleep(&ts, NULL);
}

static uint32_t now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint32_t)((uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u);
}

static void *sampler_main(void *arg)
{
    sampler_t *s = arg;
    uint32_t   n = 0u;

    while (!atomic_load(&g_stop)) {
        /* 8-byte payload: sample counter and a synthetic reading in hundredths of a unit. */
        uint8_t  payload[8];
        uint32_t reading = 2000u + (n * 7u + s->sensor_id * 131u) % 500u;
        for (int i = 0; i < 4; i++) {
            payload[i]     = (uint8_t)(n >> (8 * i));
            payload[4 + i] = (uint8_t)(reading >> (8 * i));
        }
        const int rc = reclog_append(s->log, s->sensor_id, now_ms(), payload, sizeof payload);
        if (rc == RECLOG_E_IO) {
            s->refused++;
            printf("sampler %-8s: record %u refused (storage error)\n", s->name, (unsigned)n);
        }
        n++;
        sleep_ms(SAMPLE_EVERY_MS);
    }
    return NULL;
}

int main(int argc, char **argv)
{
    static reclog_t      log;
    static storage_sim_t card;
    sampler_t  samplers[SAMPLERS] = {
        { &log, 1u, "air-temp", 0u },
        { &log, 2u, "humidity", 0u },
        { &log, 3u, "soil",     0u },
    };
    pthread_t  threads[SAMPLERS];
    unsigned   busy_at = 60u;

    if (argc > 1) {
        busy_at = (unsigned)strtoul(argv[1], NULL, 10);
    }
    setvbuf(stdout, NULL, _IOLBF, 0);

    storage_sim_init(&card, busy_at);
    if (reclog_init(&log, storage_sim_write, &card) != RECLOG_OK) {
        fprintf(stderr, "logger: cannot initialise the record log\n");
        return 1;
    }
    printf("logger: %d samplers, one record each per %d ms, status every %d ms\n",
           SAMPLERS, SAMPLE_EVERY_MS, STATUS_EVERY_MS);

    for (int i = 0; i < SAMPLERS; i++) {
        if (pthread_create(&threads[i], NULL, sampler_main, &samplers[i]) != 0) {
            fprintf(stderr, "logger: cannot start sampler %d\n", i);
            return 1;
        }
    }

    for (int t = STATUS_EVERY_MS; t <= RUN_TIME_MS; t += STATUS_EVERY_MS) {
        reclog_stats_t st;
        sleep_ms(STATUS_EVERY_MS);
        reclog_get_stats(&log, &st);
        printf("[%4d ms] records=%-5u blocks=%-4u dropped=%u\n",
               t, (unsigned)st.appended, (unsigned)st.blocks_written, (unsigned)st.dropped);
    }

    atomic_store(&g_stop, true);
    for (int i = 0; i < SAMPLERS; i++) {
        pthread_join(threads[i], NULL);
    }
    const int rc = reclog_close(&log);

    reclog_stats_t st;
    reclog_get_stats(&log, &st);
    printf("logger: stopped cleanly - %u records accepted, %u written in %u blocks, %u dropped\n",
           (unsigned)st.appended, (unsigned)st.records_written,
           (unsigned)st.blocks_written, (unsigned)st.dropped);
    reclog_destroy(&log);
    return (rc == RECLOG_OK) ? 0 : 1;
}

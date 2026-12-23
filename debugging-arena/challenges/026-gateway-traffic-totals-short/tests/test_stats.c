/* Tests for the gateway traffic counters. Do not edit: `make test` must pass with this file
 * unchanged.
 *
 *   test_stats            functional checks + full load check
 *   test_stats quick      functional checks + a short load check (used for the sanitizer pass)
 */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "gw_frame.h"
#include "gw_ingest.h"
#include "gw_stats.h"

static int g_failures;

#define CHECK(cond)                                                                    \
    do {                                                                               \
        if (!(cond)) {                                                                 \
            printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                   \
            g_failures++;                                                              \
        }                                                                              \
    } while (0)

#define CHECK_U64(actual, expected)                                                    \
    do {                                                                               \
        unsigned long long a_ = (unsigned long long)(actual);                          \
        unsigned long long e_ = (unsigned long long)(expected);                        \
        if (a_ != e_) {                                                                \
            printf("  FAIL %s:%d: %s = %llu, expected %llu (difference %lld)\n",       \
                   __FILE__, __LINE__, #actual, a_, e_, (long long)(a_ - e_));         \
            g_failures++;                                                              \
        }                                                                              \
    } while (0)

/* ---------------------------------------------------------------- functional checks */

static void test_crc_reference_value(void)
{
    printf("test_crc_reference_value\n");
    CHECK(gw_crc16((const uint8_t *)"123456789", 9) == 0x29B1u);
}

static void test_frame_round_trip(void)
{
    printf("test_frame_round_trip\n");
    uint8_t payload[10] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10 };
    uint8_t wire[GW_MAX_FRAME];
    size_t n = gw_frame_encode(3, payload, sizeof payload, wire, sizeof wire);
    CHECK(n == sizeof payload + GW_FRAME_OVERHEAD);

    gw_frame_t f;
    CHECK(gw_frame_decode(wire, n, &f) == GW_OK);
    CHECK(f.link == 3 && f.len == sizeof payload);
    CHECK(memcmp(f.payload, payload, sizeof payload) == 0);

    wire[4] ^= 0x01u;
    CHECK(gw_frame_decode(wire, n, &f) == GW_ERR_CRC);
    CHECK(gw_frame_decode(wire, n - 1u, &f) == GW_ERR_FORMAT);
    wire[0] = 0x00u;
    CHECK(gw_frame_decode(wire, n, &f) == GW_ERR_FORMAT);
}

static void test_counters_single_thread(void)
{
    printf("test_counters_single_thread\n");
    gw_stats_init();

    gw_stats_on_frame(2, 10, true);
    gw_stats_on_frame(2, 4, true);
    gw_stats_on_frame(2, 30, true);
    gw_stats_on_frame(2, 12, false);
    gw_stats_on_frame(5, 7, true);
    gw_stats_on_frame(GW_MAX_LINKS, 7, true);          /* no such link */
    gw_stats_on_format_error();

    gw_link_stats_t s;
    CHECK(gw_stats_snapshot(2, &s) == 0);
    CHECK_U64(s.frames, 3);
    CHECK_U64(s.bytes, 44);
    CHECK_U64(s.crc_errors, 1);
    CHECK_U64(s.min_len, 4);
    CHECK_U64(s.max_len, 30);

    CHECK(gw_stats_snapshot(GW_MAX_LINKS, &s) == -1);
    CHECK_U64(gw_stats_format_errors(), 2);

    gw_stats_totals(&s);
    CHECK_U64(s.frames, 4);
    CHECK_U64(s.bytes, 51);
    CHECK_U64(s.crc_errors, 1);
    CHECK_U64(s.min_len, 4);
    CHECK_U64(s.max_len, 30);

    char table[512];
    int n = gw_stats_format(table, sizeof table);
    CHECK(n > 0 && (size_t)n < sizeof table);
    CHECK(strstr(table, "unparseable input: 2") != NULL);

    gw_stats_reset();
    gw_stats_totals(&s);
    CHECK_U64(s.frames, 0);
    CHECK_U64(s.bytes, 0);
    CHECK_U64(gw_stats_format_errors(), 0);
}

/* ---------------------------------------------------------------- load check */

#define LOAD_THREADS 4u
#define LOAD_LINKS   2u

typedef struct {
    unsigned id;
    unsigned long count;
    int through_ingest;        /* 0: call gw_stats_on_frame directly, 1: go through gw_ingest */
} load_arg_t;

static pthread_mutex_t g_gate_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_gate_cond = PTHREAD_COND_INITIALIZER;
static int g_gate_open;

static void gate_wait(void)
{
    pthread_mutex_lock(&g_gate_lock);
    while (!g_gate_open) {
        pthread_cond_wait(&g_gate_cond, &g_gate_lock);
    }
    pthread_mutex_unlock(&g_gate_lock);
}

static void gate_set(int open)
{
    pthread_mutex_lock(&g_gate_lock);
    g_gate_open = open;
    pthread_cond_broadcast(&g_gate_cond);
    pthread_mutex_unlock(&g_gate_lock);
}

/* What call number i of one worker reports. Every worker uses the same sequence. */
static size_t load_len(unsigned long i)     { return 1u + (size_t)(i % 32u); }
static int    load_crc_ok(unsigned long i)  { return (i % 16u) != 15u; }
static unsigned load_link(unsigned long i)  { return (unsigned)(i % LOAD_LINKS); }

static void *load_worker(void *argp)
{
    const load_arg_t *arg = argp;
    uint8_t wire[32][GW_MAX_FRAME];
    size_t wire_len[32];

    if (arg->through_ingest) {
        for (unsigned v = 0; v < 32u; v++) {
            uint8_t payload[GW_MAX_PAYLOAD];
            memset(payload, (int)(0x40u + v), sizeof payload);
            wire_len[v] = gw_frame_encode((uint8_t)load_link(v), payload, load_len(v), wire[v], sizeof wire[v]);
            if (!load_crc_ok(v)) {
                wire[v][wire_len[v] - 1u] ^= 0xFFu;
            }
        }
    }

    gate_wait();
    for (unsigned long i = 0; i < arg->count; i++) {
        if (arg->through_ingest) {
            unsigned v = (unsigned)(i % 32u);
            (void)gw_ingest(wire[v], wire_len[v], NULL);
        } else {
            gw_stats_on_frame(load_link(i), load_len(i), load_crc_ok(i) != 0);
        }
    }
    return NULL;
}

static void run_load(const char *name, unsigned long per_thread, int through_ingest)
{
    printf("%s: %u workers x %lu frames\n", name, LOAD_THREADS, per_thread);

    /* What one worker contributes, computed the slow and obvious way. In the gw_ingest
     * variant the frame pattern repeats every 32 calls, so i % 32 selects the frame. */
    uint64_t exp_frames[LOAD_LINKS] = { 0 }, exp_bytes[LOAD_LINKS] = { 0 }, exp_crc[LOAD_LINKS] = { 0 };
    for (unsigned long i = 0; i < per_thread; i++) {
        unsigned long k = through_ingest ? (i % 32u) : i;
        unsigned link = load_link(k);
        if (load_crc_ok(k)) {
            exp_frames[link]++;
            exp_bytes[link] += load_len(k);
        } else {
            exp_crc[link]++;
        }
    }

    gw_stats_init();
    gate_set(0);
    pthread_t tid[LOAD_THREADS];
    load_arg_t arg[LOAD_THREADS];
    for (unsigned t = 0; t < LOAD_THREADS; t++) {
        arg[t] = (load_arg_t){ .id = t, .count = per_thread, .through_ingest = through_ingest };
        if (pthread_create(&tid[t], NULL, load_worker, &arg[t]) != 0) {
            printf("  FAIL: pthread_create\n");
            exit(2);
        }
    }
    gate_set(1);
    for (unsigned t = 0; t < LOAD_THREADS; t++) {
        pthread_join(tid[t], NULL);
    }

    for (unsigned link = 0; link < LOAD_LINKS; link++) {
        gw_link_stats_t s;
        CHECK(gw_stats_snapshot(link, &s) == 0);
        CHECK_U64(s.frames, exp_frames[link] * LOAD_THREADS);
        CHECK_U64(s.bytes, exp_bytes[link] * LOAD_THREADS);
        CHECK_U64(s.crc_errors, exp_crc[link] * LOAD_THREADS);
        CHECK_U64(s.min_len, link == 0 ? 1 : 2);
        CHECK_U64(s.max_len, link == 0 ? 31 : 30);     /* lengths 16 and 32 always carry a bad checksum */
    }
    CHECK_U64(gw_stats_format_errors(), 0);
}

int main(int argc, char **argv)
{
    int quick = (argc > 1 && strcmp(argv[1], "quick") == 0);
    unsigned long direct = quick ? 20000ul : 2000000ul;
    unsigned long ingest = quick ? 5000ul : 300000ul;

    alarm(60);                                  /* never hang a CI run */
    setvbuf(stdout, NULL, _IOLBF, 0);

    test_crc_reference_value();
    test_frame_round_trip();
    test_counters_single_thread();
    run_load("test_load_direct", direct, 0);
    run_load("test_load_through_ingest", ingest, 1);

    if (g_failures != 0) {
        printf("\n%d check(s) FAILED\n", g_failures);
        return 1;
    }
    printf("\nall checks passed\n");
    return 0;
}

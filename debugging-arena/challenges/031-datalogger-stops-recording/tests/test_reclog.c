/* Tests for the record log. Do not edit: `make test` must pass with this file unchanged.
 *
 * The sink used here keeps every block it accepts and can be told to refuse blocks, which is
 * how the tests reproduce a storage error without any hardware.
 */
#include "reclog.h"
#include "harness.h"

#include <stdlib.h>

/* ---- capturing sink ------------------------------------------------------------------ */
#define CAP_MAX_BYTES (4u * 1024u * 1024u)

typedef struct {
    pthread_mutex_t mu;
    uint8_t        *bytes;        /* every accepted block, back to back                    */
    size_t          used;
    size_t          block_end[20000];
    size_t          blocks;
    unsigned        calls;
    unsigned        fail_next;    /* refuse this many upcoming calls                       */
    unsigned        fail_every;   /* additionally refuse every n-th call (0 = off)         */
} capture_t;

static capture_t g_cap = { .mu = PTHREAD_MUTEX_INITIALIZER };

static void cap_reset(unsigned fail_next, unsigned fail_every)
{
    pthread_mutex_lock(&g_cap.mu);
    if (g_cap.bytes == NULL) {
        g_cap.bytes = malloc(CAP_MAX_BYTES);
        if (g_cap.bytes == NULL) {
            printf("FAIL: out of memory in the test itself\n");
            exit(2);
        }
    }
    g_cap.used = 0u;
    g_cap.blocks = 0u;
    g_cap.calls = 0u;
    g_cap.fail_next = fail_next;
    g_cap.fail_every = fail_every;
    pthread_mutex_unlock(&g_cap.mu);
}

static int cap_sink(void *ctx, const uint8_t *block, size_t len)
{
    capture_t *c = ctx;
    int        rc = 0;

    pthread_mutex_lock(&c->mu);
    c->calls++;
    if (c->fail_next > 0u) {
        c->fail_next--;
        rc = -1;
    } else if (c->fail_every != 0u && (c->calls % c->fail_every) == 0u) {
        rc = -1;
    } else if (c->used + len > CAP_MAX_BYTES || c->blocks >= sizeof c->block_end / sizeof c->block_end[0]) {
        rc = -1;
    } else {
        memcpy(&c->bytes[c->used], block, len);
        c->used += len;
        c->block_end[c->blocks++] = c->used;
    }
    pthread_mutex_unlock(&c->mu);
    return rc;
}

/* Walk every stored block; call visit() for each record. Returns the record count, or -1 if
 * a block does not decode cleanly. */
typedef void (*visit_fn)(void *ctx, uint8_t sensor, uint32_t ts, const uint8_t *payload, size_t len);

static long cap_walk(visit_fn visit, void *ctx)
{
    long   count = 0;
    size_t start = 0u;

    for (size_t b = 0; b < g_cap.blocks; b++) {
        const uint8_t *block = &g_cap.bytes[start];
        const size_t   blen = g_cap.block_end[b] - start;
        size_t         off = 0u;
        int            r;
        uint8_t        sensor;
        uint32_t       ts;
        const uint8_t *payload;
        size_t         len;

        if (blen > RECLOG_BLOCK_SIZE) {
            return -1;
        }
        while ((r = reclog_next_record(block, blen, &off, &sensor, &ts, &payload, &len)) == 1) {
            if (visit != NULL) {
                visit(ctx, sensor, ts, payload, len);
            }
            count++;
        }
        if (r != 0) {
            return -1;
        }
        start = g_cap.block_end[b];
    }
    return count;
}

/* ---- test 1: what goes in comes out --------------------------------------------------- */
typedef struct {
    uint32_t next_ts;
    int      bad;
} rt_ctx_t;

static void rt_visit(void *ctx, uint8_t sensor, uint32_t ts, const uint8_t *payload, size_t len)
{
    rt_ctx_t *c = ctx;
    const size_t want_len = c->next_ts % (RECLOG_MAX_PAYLOAD + 1u);

    if (ts != c->next_ts || sensor != (uint8_t)(ts * 3u) || len != want_len) {
        c->bad++;
    } else {
        for (size_t i = 0; i < len; i++) {
            if (payload[i] != (uint8_t)(ts + i)) {
                c->bad++;
                break;
            }
        }
    }
    c->next_ts++;
}

static void test_round_trip(void)
{
    reclog_t log;
    uint8_t  payload[RECLOG_MAX_PAYLOAD + 1u];
    enum { N = 500 };

    h_begin("records come back out of the sink unchanged");
    cap_reset(0u, 0u);
    CHECK(reclog_init(&log, cap_sink, &g_cap) == RECLOG_OK);

    for (uint32_t n = 0; n < N; n++) {
        const size_t len = n % (RECLOG_MAX_PAYLOAD + 1u);
        for (size_t i = 0; i < len; i++) {
            payload[i] = (uint8_t)(n + i);
        }
        CHECK(reclog_append(&log, (uint8_t)(n * 3u), n, payload, len) == RECLOG_OK);
    }
    CHECK(reclog_append(&log, 1u, 0u, payload, RECLOG_MAX_PAYLOAD + 1u) == RECLOG_E_TOO_BIG);
    CHECK(reclog_append(&log, 1u, 0u, NULL, 4u) == RECLOG_E_ARG);
    CHECK(reclog_flush(&log) == RECLOG_OK);

    rt_ctx_t ctx = { 0u, 0 };
    CHECK(cap_walk(rt_visit, &ctx) == N);
    CHECK(ctx.bad == 0);

    reclog_stats_t st;
    reclog_get_stats(&log, &st);
    CHECK(st.appended == N);
    CHECK(st.records_written == N);
    CHECK(st.dropped == 0u);
    CHECK(st.sink_errors == 0u);
    CHECK(st.blocks_written == g_cap.blocks);
    reclog_destroy(&log);
    h_end();
}

/* ---- test 2: one refused block, then the card works again ----------------------------- */
typedef struct {
    reclog_t *log;
    uint32_t  ts;
    int       rc;
    gate_t    done;
} late_append_t;

static void *late_append_main(void *arg)
{
    late_append_t *la = arg;
    const uint8_t  payload[8] = { 9, 9, 9, 9, 9, 9, 9, 9 };

    la->rc = reclog_append(la->log, 7u, la->ts, payload, sizeof payload);
    gate_open(&la->done);
    return NULL;
}

static void test_storage_error_then_recovery(void)
{
    static reclog_t      log;
    static late_append_t other = { NULL, 0u, 0, GATE_INITIALIZER };
    const uint8_t  payload[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
    const unsigned per_block = RECLOG_BLOCK_SIZE / (RECLOG_HEADER_SIZE + sizeof payload);
    pthread_t      th;
    int            rc = RECLOG_OK;
    unsigned       accepted = 0u;

    h_begin("the log keeps working after the sink refused one block");
    cap_reset(1u, 0u);                       /* the first block write is refused */
    CHECK(reclog_init(&log, cap_sink, &g_cap) == RECLOG_OK);

    /* Fill exactly one block; the next record needs the (failing) sink. */
    for (unsigned n = 0; n < per_block + 1u; n++) {
        rc = reclog_append(&log, 5u, n, payload, sizeof payload);
        if (rc != RECLOG_OK) {
            break;
        }
        accepted++;
    }
    CHECK(accepted == per_block);
    CHECK(rc == RECLOG_E_IO);

    /* Another sampler carries on. The sink works again, so its record must be accepted -
     * and above all the call must come back. */
    other.log = &log;
    other.ts = 1000u;
    if (pthread_create(&th, NULL, late_append_main, &other) != 0) {
        printf("FAIL: cannot create a thread in the test itself\n");
        exit(2);
    }
    if (!gate_wait(&other.done, 2000)) {
        printf("  FAIL: a reclog_append() issued after a refused record has not returned\n"
               "        after 2 s. The log is stuck; nothing more can be recorded.\n");
        printf("\nFAILED: the log stops working after a storage error\n");
        exit(1);
    }
    pthread_join(th, NULL);
    CHECK(other.rc == RECLOG_OK);

    /* The thread that saw the error can continue as well. */
    CHECK(reclog_append(&log, 5u, 2000u, payload, sizeof payload) == RECLOG_OK);

    reclog_stats_t st;
    reclog_get_stats(&log, &st);
    CHECK(st.dropped == 1u);
    CHECK(st.sink_errors == 1u);
    CHECK(st.appended == per_block + 2u);
    CHECK(st.blocks_written == 1u);

    CHECK(reclog_close(&log) == RECLOG_OK);
    CHECK(cap_walk(NULL, NULL) == (long)per_block + 2);
    CHECK(reclog_append(&log, 5u, 3000u, payload, sizeof payload) == RECLOG_E_CLOSED);
    CHECK(reclog_append(&log, 5u, 3001u, payload, sizeof payload) == RECLOG_E_CLOSED);
    reclog_destroy(&log);
    h_end();
}

/* ---- test 3: several samplers, a card that keeps refusing blocks ---------------------- */
enum { ST_THREADS = 4, ST_RECORDS = 3000 };

typedef struct {
    reclog_t *log;
    uint8_t   id;
    unsigned  ok;
    unsigned  refused;
    unsigned  other;
} st_writer_t;

typedef struct {
    uint32_t last_seq[ST_THREADS];
    int      seen[ST_THREADS];
    unsigned count[ST_THREADS];
    int      bad;
} st_ctx_t;

static void *st_writer_main(void *arg)
{
    st_writer_t *w = arg;

    for (uint32_t seq = 0; seq < ST_RECORDS; seq++) {
        uint8_t payload[6] = { w->id, (uint8_t)seq, (uint8_t)(seq >> 8), 0xC3u, 0x3Cu, w->id };
        const int rc = reclog_append(w->log, w->id, seq, payload, sizeof payload);
        if (rc == RECLOG_OK) {
            w->ok++;
        } else if (rc == RECLOG_E_IO) {
            w->refused++;
        } else {
            w->other++;
        }
    }
    return NULL;
}

static void st_visit(void *ctx, uint8_t sensor, uint32_t ts, const uint8_t *payload, size_t len)
{
    st_ctx_t *c = ctx;

    if (sensor >= ST_THREADS || len != 6u || payload[0] != sensor || payload[5] != sensor ||
        payload[3] != 0xC3u || payload[4] != 0x3Cu ||
        (uint32_t)(payload[1] | (payload[2] << 8)) != ts) {
        c->bad++;
        return;
    }
    /* Records of one sampler must appear in the order it appended them, each at most once. */
    if (c->seen[sensor] && ts <= c->last_seq[sensor]) {
        c->bad++;
    }
    c->seen[sensor] = 1;
    c->last_seq[sensor] = ts;
    c->count[sensor]++;
}

static void test_many_samplers_flaky_card(void)
{
    static reclog_t log;
    st_writer_t     w[ST_THREADS];
    pthread_t       th[ST_THREADS];
    unsigned        total_ok = 0u, total_refused = 0u;

    h_begin("four samplers and a sink that refuses every 7th block");
    cap_reset(0u, 7u);
    CHECK(reclog_init(&log, cap_sink, &g_cap) == RECLOG_OK);

    for (int i = 0; i < ST_THREADS; i++) {
        w[i] = (st_writer_t){ &log, (uint8_t)i, 0u, 0u, 0u };
        if (pthread_create(&th[i], NULL, st_writer_main, &w[i]) != 0) {
            printf("FAIL: cannot create a thread in the test itself\n");
            exit(2);
        }
    }
    for (int i = 0; i < ST_THREADS; i++) {
        pthread_join(th[i], NULL);
    }

    /* The sink never refuses twice in a row, so one retry is always enough. */
    int rc = reclog_flush(&log);
    if (rc != RECLOG_OK) {
        rc = reclog_flush(&log);
    }
    CHECK(rc == RECLOG_OK);

    st_ctx_t ctx;
    memset(&ctx, 0, sizeof ctx);
    const long stored = cap_walk(st_visit, &ctx);
    CHECK(ctx.bad == 0);
    for (int i = 0; i < ST_THREADS; i++) {
        CHECK(w[i].other == 0u);
        CHECK(w[i].ok + w[i].refused == ST_RECORDS);
        CHECK(ctx.count[i] == w[i].ok);          /* every accepted record is stored once */
        total_ok += w[i].ok;
        total_refused += w[i].refused;
    }
    CHECK(stored == (long)total_ok);
    CHECK(total_refused > 0u);

    reclog_stats_t st;
    reclog_get_stats(&log, &st);
    CHECK(st.appended == total_ok);
    CHECK(st.dropped == total_refused);
    CHECK(st.records_written == total_ok);
    reclog_destroy(&log);
    h_end();
}

int main(void)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    h_watchdog(8);

    test_round_trip();
    test_storage_error_then_recovery();
    test_many_samplers_flaky_card();

    return h_finish();
}

/* Tests for the segment index. Do not edit: `make test` must pass with this file as it is.
 *
 * Plain C, no framework: every test prints its name before it runs, so when the process
 * dies you can see which scenario it was in. The suite checks behaviour (what is left in the
 * index, in which order, and how many heap blocks are alive), not how the code is written. */
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mem.h"
#include "segstore.h"

static int g_failures;

#define CHECK(cond)                                                                     \
    do {                                                                                \
        if (!(cond)) {                                                                  \
            printf("    FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                  \
            g_failures++;                                                               \
        }                                                                               \
    } while (0)

#define RUN(test)                                                                       \
    do {                                                                                \
        printf("[ RUN  ] %s\n", #test);                                                 \
        fflush(stdout);                                                                 \
        int before = g_failures;                                                        \
        test();                                                                         \
        printf("[ %s ] %s\n", g_failures == before ? " OK " : "FAIL", #test);           \
        fflush(stdout);                                                                 \
    } while (0)

/* A store holds: 1 block for itself + 1 per segment + 1 per labelled segment. */
static size_t g_baseline;

static struct segstore *make_store(size_t n, const uint32_t *last_ts, const char *const *labels)
{
    g_baseline = mem_live();
    struct segstore *st = segstore_create();
    CHECK(st != NULL);
    for (size_t i = 0; i < n; i++) {
        struct seg_info info;
        memset(&info, 0, sizeof info);
        info.id = (uint32_t)(10 + i);
        info.last_ts = last_ts[i];
        info.first_ts = last_ts[i] >= 50 ? last_ts[i] - 50 : 0;
        info.bytes = (uint32_t)(1000 + i);
        info.label = labels != NULL ? labels[i] : NULL;
        CHECK(segstore_add(st, &info) == 0);
    }
    return st;
}

/* The index must contain exactly the ids in `expect`, oldest first, and stay consistent. */
static void expect_ids(const struct segstore *st, const uint32_t *expect, size_t n)
{
    struct seg_info got[1024];
    uint64_t bytes = 0;
    size_t count = segstore_list(st, got, sizeof got / sizeof got[0]);

    CHECK(count == n);
    CHECK(segstore_count(st) == n);
    for (size_t i = 0; i < n && i < count; i++) {
        CHECK(got[i].id == expect[i]);
        bytes += got[i].bytes;
        struct seg_info one;
        CHECK(segstore_get(st, expect[i], &one));
        CHECK(one.id == expect[i]);
    }
    if (count == n) {
        CHECK(segstore_bytes(st) == bytes);
    }
}

static void test_add_list_get(void)
{
    static const uint32_t ts[] = { 100, 200, 300 };
    static const char *const labels[] = { "boot", NULL, "alarm" };
    struct segstore *st = make_store(3, ts, labels);
    static const uint32_t ids[] = { 10, 11, 12 };
    struct seg_info info;

    expect_ids(st, ids, 3);
    CHECK(segstore_get(st, 12, &info) && info.label != NULL && strcmp(info.label, "alarm") == 0);
    CHECK(segstore_get(st, 11, &info) && info.label == NULL);
    CHECK(!segstore_get(st, 13, NULL));
    CHECK(mem_live() == g_baseline + 1 + 3 + 2);

    /* ids must increase, time must not run backwards inside a segment */
    struct seg_info bad = { .id = 12, .first_ts = 1, .last_ts = 2, .bytes = 1 };
    CHECK(segstore_add(st, &bad) == -1);
    bad.id = 40; bad.first_ts = 9; bad.last_ts = 8;
    CHECK(segstore_add(st, &bad) == -1);
    expect_ids(st, ids, 3);

    segstore_destroy(st);
    CHECK(mem_live() == g_baseline);
}

static void test_purge_nothing_to_do(void)
{
    static const uint32_t ts[] = { 100, 200, 300 };
    struct segstore *st = make_store(3, ts, NULL);
    static const uint32_t ids[] = { 10, 11, 12 };

    CHECK(segstore_purge_before(st, 100) == 0);      /* strictly older than the cutoff only */
    expect_ids(st, ids, 3);
    CHECK(segstore_purge_before(st, 0) == 0);
    expect_ids(st, ids, 3);
    segstore_destroy(st);
    CHECK(mem_live() == g_baseline);
}

static void test_purge_empty_index(void)
{
    struct segstore *st = make_store(0, NULL, NULL);
    CHECK(segstore_purge_before(st, 1000) == 0);
    CHECK(segstore_count(st) == 0);
    segstore_destroy(st);
    CHECK(mem_live() == g_baseline);
}

static void test_purge_oldest_only(void)
{
    static const uint32_t ts[] = { 100, 200, 300, 400 };
    static const char *const labels[] = { "boot", NULL, NULL, NULL };
    struct segstore *st = make_store(4, ts, labels);
    static const uint32_t ids[] = { 11, 12, 13 };

    CHECK(segstore_purge_before(st, 150) == 1);
    expect_ids(st, ids, 3);
    CHECK(!segstore_get(st, 10, NULL));
    CHECK(mem_live() == g_baseline + 1 + 3);         /* the record and its label are gone */
    segstore_destroy(st);
    CHECK(mem_live() == g_baseline);
}

static void test_purge_two_days_of_history(void)
{
    /* The situation from the field: the oldest half of the index has aged out. */
    static const uint32_t ts[] = { 100, 200, 300, 400, 500, 600, 700, 800 };
    struct segstore *st = make_store(8, ts, NULL);
    static const uint32_t ids[] = { 14, 15, 16, 17 };

    CHECK(segstore_purge_before(st, 450) == 4);
    expect_ids(st, ids, 4);
    CHECK(mem_live() == g_baseline + 1 + 4);

    /* the index is still usable afterwards */
    struct seg_info more = { .id = 99, .first_ts = 900, .last_ts = 950, .bytes = 7, .label = "x" };
    CHECK(segstore_add(st, &more) == 0);
    static const uint32_t ids2[] = { 14, 15, 16, 17, 99 };
    expect_ids(st, ids2, 5);
    segstore_destroy(st);
    CHECK(mem_live() == g_baseline);
}

static void test_purge_everything(void)
{
    static const uint32_t ts[] = { 100, 200, 300 };
    static const char *const labels[] = { "a", "b", "c" };
    struct segstore *st = make_store(3, ts, labels);

    CHECK(segstore_purge_before(st, 1000) == 3);
    expect_ids(st, NULL, 0);
    CHECK(mem_live() == g_baseline + 1);
    CHECK(segstore_purge_before(st, 1000) == 0);

    struct seg_info again = { .id = 5, .first_ts = 1, .last_ts = 2, .bytes = 3 };
    CHECK(segstore_add(st, &again) == 0);            /* ids restart is fine on an empty index */
    static const uint32_t ids[] = { 5 };
    expect_ids(st, ids, 1);
    segstore_destroy(st);
    CHECK(mem_live() == g_baseline);
}

static void test_purge_skips_pinned(void)
{
    static const uint32_t ts[] = { 100, 200, 300, 400, 500 };
    static const char *const labels[] = { NULL, "alarm", NULL, NULL, NULL };
    struct segstore *st = make_store(5, ts, labels);
    static const uint32_t ids[] = { 11, 13, 14 };
    struct seg_info info;

    CHECK(segstore_pin(st, 11, true));
    CHECK(!segstore_pin(st, 77, true));
    CHECK(segstore_purge_before(st, 350) == 2);
    expect_ids(st, ids, 3);
    CHECK(segstore_get(st, 11, &info) && info.pinned && strcmp(info.label, "alarm") == 0);

    CHECK(segstore_pin(st, 11, false));
    CHECK(segstore_purge_before(st, 350) == 1);
    static const uint32_t ids2[] = { 13, 14 };
    expect_ids(st, ids2, 2);
    segstore_destroy(st);
    CHECK(mem_live() == g_baseline);
}

static void test_purge_out_of_order_ages(void)
{
    /* After a clock correction the time stamps are not monotonic: old and young segments
     * alternate, and the newest record in the index is one of the old ones. */
    static const uint32_t ts[] = { 900, 100, 800, 120, 700, 130, 140 };
    struct segstore *st = make_store(7, ts, NULL);
    static const uint32_t ids[] = { 10, 12, 14 };

    CHECK(segstore_purge_before(st, 500) == 4);
    expect_ids(st, ids, 3);
    CHECK(mem_live() == g_baseline + 1 + 3);
    segstore_destroy(st);
    CHECK(mem_live() == g_baseline);
}

static void test_quota(void)
{
    static const uint32_t ts[] = { 100, 200, 300, 400 };
    struct segstore *st = make_store(4, ts, NULL);   /* 1000 + 1001 + 1002 + 1003 bytes */
    static const uint32_t ids[] = { 11, 13 };

    CHECK(segstore_enforce_quota(st, 5000) == 0);
    CHECK(segstore_pin(st, 11, true));
    CHECK(segstore_enforce_quota(st, 2500) == 2);    /* 10 and 12 go, pinned 11 stays */
    expect_ids(st, ids, 2);
    CHECK(segstore_enforce_quota(st, 0) == 1);       /* only the pinned one survives */
    static const uint32_t ids2[] = { 11 };
    expect_ids(st, ids2, 1);
    segstore_destroy(st);
    CHECK(mem_live() == g_baseline);
}

static void test_purge_against_model(void)
{
    /* 300 segments with pseudo-random ages and pins, purged in three passes; a plain array
     * is the reference for what must be left. Fixed seed: identical on every run. */
    enum { N = 300 };
    static uint32_t ts[N];
    static uint32_t expect[N];
    static unsigned char pinned[N], gone[N];
    uint32_t lcg = 2463534242u;

    for (size_t i = 0; i < N; i++) {
        lcg = lcg * 1664525u + 1013904223u;
        ts[i] = 1000 + (lcg >> 8) % 9000;
        pinned[i] = (unsigned char)(((lcg >> 4) % 7) == 0);
        gone[i] = 0;
    }
    struct segstore *st = make_store(N, ts, NULL);
    size_t labelled = 0;
    for (size_t i = 0; i < N; i++) {
        if (pinned[i]) {
            CHECK(segstore_pin(st, (uint32_t)(10 + i), true));
        }
    }

    static const uint32_t cutoffs[] = { 3000, 3000, 6500, 10001 };
    size_t left = N;
    for (size_t c = 0; c < sizeof cutoffs / sizeof cutoffs[0]; c++) {
        size_t should_go = 0, n = 0;
        for (size_t i = 0; i < N; i++) {
            if (!gone[i] && !pinned[i] && ts[i] < cutoffs[c]) {
                gone[i] = 1;
                should_go++;
            }
            if (!gone[i]) {
                expect[n++] = (uint32_t)(10 + i);
            }
        }
        left -= should_go;
        CHECK(segstore_purge_before(st, cutoffs[c]) == should_go);
        expect_ids(st, expect, n);
        CHECK(n == left);
        CHECK(mem_live() == g_baseline + 1 + left + labelled);
    }
    segstore_destroy(st);
    CHECK(mem_live() == g_baseline);
}

int main(void)
{
    RUN(test_add_list_get);
    RUN(test_quota);
    RUN(test_purge_nothing_to_do);
    RUN(test_purge_empty_index);
    RUN(test_purge_oldest_only);
    RUN(test_purge_two_days_of_history);
    RUN(test_purge_everything);
    RUN(test_purge_skips_pinned);
    RUN(test_purge_out_of_order_ages);
    RUN(test_purge_against_model);

    if (g_failures != 0) {
        printf("\n%d check(s) failed\n", g_failures);
        return 1;
    }
    printf("\nall tests passed\n");
    return 0;
}

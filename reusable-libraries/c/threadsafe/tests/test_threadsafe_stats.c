/**
 * @file test_threadsafe_stats.c
 * @brief Tests of the atomic statistics counter set.
 *
 * The concurrent tests check totals that are only exact if no update is ever lost: with a
 * plain `counter++` instead of an atomic add they fail (and ThreadSanitizer reports the race).
 */
#include <stddef.h>
#include <stdint.h>

#include "eos/compiler.h"
#include "eos/osal.h"
#include "eos/threadsafe_stats.h"
#include "utest.h"

/* The usual way to name counters: an enum whose last entry is the count. */
enum {
    STAT_FRAMES,
    STAT_BYTES,
    STAT_ERRORS,
    STAT_MAX_DEPTH,
    STAT_COUNT
};

enum { THREADS = 4, ROUNDS = 50000 };

TEST(init_rejects_bad_arguments)
{
    eos_threadsafe_stats_t stats;
    eos_threadsafe_stats_cell_t cells[STAT_COUNT];
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_stats_init(NULL, cells, STAT_COUNT));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_stats_init(&stats, NULL, STAT_COUNT));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_stats_init(&stats, cells, 0));
    EXPECT_EQ_UINT(0u, eos_threadsafe_stats_count(NULL));
}

TEST(null_and_out_of_range_are_rejected_everywhere)
{
    eos_threadsafe_stats_t stats;
    eos_threadsafe_stats_cell_t cells[STAT_COUNT];
    eos_threadsafe_stats_value_t value = 123;
    eos_threadsafe_stats_value_t all[STAT_COUNT];
    ASSERT_EQ_INT(EOS_OK, eos_threadsafe_stats_init(&stats, cells, STAT_COUNT));
    EXPECT_EQ_UINT((size_t)STAT_COUNT, eos_threadsafe_stats_count(&stats));

    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_stats_add(NULL, 0, 1));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_stats_inc(NULL, 0));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_stats_set(NULL, 0, 1));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_stats_update_max(NULL, 0, 1));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_stats_get(NULL, 0, &value));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_stats_get(&stats, 0, NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_stats_take(NULL, 0, &value));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_stats_take(&stats, 0, NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_stats_snapshot(NULL, all, STAT_COUNT));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_stats_snapshot(&stats, NULL, STAT_COUNT));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_stats_snapshot(&stats, all, STAT_COUNT - 1));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_stats_reset(NULL));

    /* First index past the end, and the largest possible index. */
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_threadsafe_stats_add(&stats, STAT_COUNT, 1));
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_threadsafe_stats_inc(&stats, SIZE_MAX));
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_threadsafe_stats_set(&stats, STAT_COUNT, 1));
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_threadsafe_stats_update_max(&stats, STAT_COUNT, 1));
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_threadsafe_stats_get(&stats, STAT_COUNT, &value));
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_threadsafe_stats_take(&stats, STAT_COUNT, &value));
    EXPECT_EQ_UINT(123u, value); /* outputs untouched by failed calls */

    /* None of the rejected calls changed a counter. */
    for (size_t i = 0; i < (size_t)STAT_COUNT; i++) {
        EXPECT_EQ_INT(EOS_OK, eos_threadsafe_stats_get(&stats, i, &value));
        EXPECT_EQ_UINT(0u, value);
    }
}

TEST(add_inc_set_get_take_snapshot_reset)
{
    eos_threadsafe_stats_t stats;
    eos_threadsafe_stats_cell_t cells[STAT_COUNT];
    eos_threadsafe_stats_value_t value = 0;
    eos_threadsafe_stats_value_t all[STAT_COUNT + 1] = {9, 9, 9, 9, 9};
    ASSERT_EQ_INT(EOS_OK, eos_threadsafe_stats_init(&stats, cells, STAT_COUNT));

    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_stats_inc(&stats, STAT_FRAMES));
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_stats_inc(&stats, STAT_FRAMES));
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_stats_add(&stats, STAT_BYTES, 1500));
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_stats_add(&stats, STAT_BYTES, 0)); /* adding 0 is fine */
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_stats_set(&stats, STAT_ERRORS, 7));

    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_stats_get(&stats, STAT_FRAMES, &value));
    EXPECT_EQ_UINT(2u, value);

    /* A larger output array is allowed; only the first STAT_COUNT entries are written. */
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_stats_snapshot(&stats, all, EOS_ARRAY_LEN(all)));
    EXPECT_EQ_UINT(2u, all[STAT_FRAMES]);
    EXPECT_EQ_UINT(1500u, all[STAT_BYTES]);
    EXPECT_EQ_UINT(7u, all[STAT_ERRORS]);
    EXPECT_EQ_UINT(0u, all[STAT_MAX_DEPTH]);
    EXPECT_EQ_UINT(9u, all[STAT_COUNT]);

    /* take returns the value and restarts the counter from zero. */
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_stats_take(&stats, STAT_BYTES, &value));
    EXPECT_EQ_UINT(1500u, value);
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_stats_take(&stats, STAT_BYTES, &value));
    EXPECT_EQ_UINT(0u, value);

    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_stats_reset(&stats));
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_stats_snapshot(&stats, all, STAT_COUNT));
    for (size_t i = 0; i < (size_t)STAT_COUNT; i++) {
        EXPECT_EQ_UINT(0u, all[i]);
    }
}

TEST(update_max_only_ever_raises)
{
    eos_threadsafe_stats_t stats;
    eos_threadsafe_stats_cell_t cells[1];
    eos_threadsafe_stats_value_t value = 0;
    ASSERT_EQ_INT(EOS_OK, eos_threadsafe_stats_init(&stats, cells, 1));

    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_stats_update_max(&stats, 0, 0));
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_stats_update_max(&stats, 0, 5));
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_stats_update_max(&stats, 0, 3)); /* lower: ignored */
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_stats_update_max(&stats, 0, 5)); /* equal: ignored */
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_stats_get(&stats, 0, &value));
    EXPECT_EQ_UINT(5u, value);
    EXPECT_EQ_INT(EOS_OK,
                  eos_threadsafe_stats_update_max(&stats, 0, EOS_THREADSAFE_STATS_VALUE_MAX));
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_stats_get(&stats, 0, &value));
    EXPECT_EQ_UINT(EOS_THREADSAFE_STATS_VALUE_MAX, value);
}

TEST(counter_wraps_to_zero_past_its_maximum)
{
    eos_threadsafe_stats_t stats;
    eos_threadsafe_stats_cell_t cells[1];
    eos_threadsafe_stats_value_t value = 0;
    ASSERT_EQ_INT(EOS_OK, eos_threadsafe_stats_init(&stats, cells, 1));
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_stats_set(&stats, 0, EOS_THREADSAFE_STATS_VALUE_MAX));
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_stats_inc(&stats, 0));
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_stats_get(&stats, 0, &value));
    EXPECT_EQ_UINT(0u, value); /* unsigned wrap: defined behaviour, documented */
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_stats_add(&stats, 0, EOS_THREADSAFE_STATS_VALUE_MAX));
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_stats_add(&stats, 0, 3));
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_stats_get(&stats, 0, &value));
    EXPECT_EQ_UINT(2u, value);
}

/* ---- concurrent updates ----------------------------------------------------------------- */

struct updater_ctx {
    eos_threadsafe_stats_t *stats;
    unsigned id;
    eos_status_t error;
};

static void note(struct updater_ctx *ctx, eos_status_t st)
{
    if ((st != EOS_OK) && (ctx->error == EOS_OK)) {
        ctx->error = st;
    }
}

static void updater_thread(void *arg)
{
    struct updater_ctx *ctx = (struct updater_ctx *)arg;
    for (unsigned i = 1; i <= (unsigned)ROUNDS; i++) {
        note(ctx, eos_threadsafe_stats_inc(ctx->stats, STAT_FRAMES));
        note(ctx, eos_threadsafe_stats_add(ctx->stats, STAT_BYTES, 3));
        /* Samples differ per thread; the largest of all is THREADS * ROUNDS. */
        note(ctx, eos_threadsafe_stats_update_max(ctx->stats, STAT_MAX_DEPTH,
                                                  (eos_threadsafe_stats_value_t)i * ctx->id));
    }
}

TEST(concurrent_updates_lose_nothing)
{
    eos_threadsafe_stats_t stats;
    eos_threadsafe_stats_cell_t cells[STAT_COUNT];
    eos_osal_thread_t threads[THREADS];
    struct updater_ctx ctx[THREADS];
    eos_threadsafe_stats_value_t all[STAT_COUNT];
    ASSERT_EQ_INT(EOS_OK, eos_threadsafe_stats_init(&stats, cells, STAT_COUNT));

    for (unsigned i = 0; i < (unsigned)THREADS; i++) {
        ctx[i] = (struct updater_ctx){&stats, i + 1u, EOS_OK};
        ASSERT_EQ_INT(EOS_OK, eos_osal_thread_create(&threads[i], NULL, updater_thread, &ctx[i]));
    }
    for (unsigned i = 0; i < (unsigned)THREADS; i++) {
        ASSERT_EQ_INT(EOS_OK, eos_osal_thread_join(&threads[i]));
        EXPECT_EQ_INT(EOS_OK, ctx[i].error);
    }
    /* Read after join: join synchronises, so these relaxed loads see every update. */
    ASSERT_EQ_INT(EOS_OK, eos_threadsafe_stats_snapshot(&stats, all, STAT_COUNT));
    EXPECT_EQ_UINT((unsigned long long)THREADS * ROUNDS, all[STAT_FRAMES]);
    EXPECT_EQ_UINT((unsigned long long)THREADS * ROUNDS * 3u, all[STAT_BYTES]);
    EXPECT_EQ_UINT((unsigned long long)THREADS * ROUNDS, all[STAT_MAX_DEPTH]);
    EXPECT_EQ_UINT(0u, all[STAT_ERRORS]); /* a neighbouring counter nobody touched */
}

struct drainer_ctx {
    eos_threadsafe_stats_t *stats;
    eos_osal_sem_t *stop; /* given by main when the updaters are done */
    eos_threadsafe_stats_value_t drained;
    eos_status_t error;
};

static void drainer_thread(void *arg)
{
    struct drainer_ctx *ctx = (struct drainer_ctx *)arg;
    /* Keep draining until told to stop: the periodic "report and restart" pattern, run as
     * fast as possible to collide with the adders as often as possible. */
    while (eos_osal_sem_take(ctx->stop, EOS_OSAL_NO_WAIT) != EOS_OK) {
        eos_threadsafe_stats_value_t part = 0;
        const eos_status_t st = eos_threadsafe_stats_take(ctx->stats, STAT_FRAMES, &part);
        if (st != EOS_OK) {
            ctx->error = st;
            return;
        }
        ctx->drained += part;
    }
}

TEST(take_racing_with_add_conserves_the_total)
{
    /* THREADS adders add a known total while another thread keeps doing read-and-reset.
     * (drained so far) + (what is left at the end) must equal the total exactly. With a
     * separate read followed by a reset, increments landing in between would vanish. */
    eos_threadsafe_stats_t stats;
    eos_threadsafe_stats_cell_t cells[STAT_COUNT];
    eos_osal_thread_t threads[THREADS];
    eos_osal_thread_t drainer;
    eos_osal_sem_t stop;
    struct updater_ctx ctx[THREADS];
    ASSERT_EQ_INT(EOS_OK, eos_threadsafe_stats_init(&stats, cells, STAT_COUNT));
    ASSERT_EQ_INT(EOS_OK, eos_osal_sem_init(&stop, 0, 1));
    struct drainer_ctx dctx = {&stats, &stop, 0, EOS_OK};

    ASSERT_EQ_INT(EOS_OK, eos_osal_thread_create(&drainer, NULL, drainer_thread, &dctx));
    for (unsigned i = 0; i < (unsigned)THREADS; i++) {
        ctx[i] = (struct updater_ctx){&stats, i + 1u, EOS_OK};
        ASSERT_EQ_INT(EOS_OK, eos_osal_thread_create(&threads[i], NULL, updater_thread, &ctx[i]));
    }
    for (unsigned i = 0; i < (unsigned)THREADS; i++) {
        ASSERT_EQ_INT(EOS_OK, eos_osal_thread_join(&threads[i]));
        EXPECT_EQ_INT(EOS_OK, ctx[i].error);
    }
    ASSERT_EQ_INT(EOS_OK, eos_osal_sem_give(&stop));
    ASSERT_EQ_INT(EOS_OK, eos_osal_thread_join(&drainer));
    EXPECT_EQ_INT(EOS_OK, dctx.error);

    eos_threadsafe_stats_value_t left = 0;
    ASSERT_EQ_INT(EOS_OK, eos_threadsafe_stats_take(&stats, STAT_FRAMES, &left));
    EXPECT_EQ_UINT((unsigned long long)THREADS * ROUNDS, dctx.drained + left);
    EXPECT_EQ_INT(EOS_OK, eos_osal_sem_destroy(&stop));
}

int main(void)
{
    RUN_TEST(init_rejects_bad_arguments);
    RUN_TEST(null_and_out_of_range_are_rejected_everywhere);
    RUN_TEST(add_inc_set_get_take_snapshot_reset);
    RUN_TEST(update_max_only_ever_raises);
    RUN_TEST(counter_wraps_to_zero_past_its_maximum);
    RUN_TEST(concurrent_updates_lose_nothing);
    RUN_TEST(take_racing_with_add_conserves_the_total);
    return UTEST_REPORT();
}

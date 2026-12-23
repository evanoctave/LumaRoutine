/**
 * @file test_threadsafe_spsc.c
 * @brief Tests of the single-producer single-consumer lock-free queue.
 *
 * The two-thread stress test is the one that matters most, and it matters most under
 * ThreadSanitizer (`make TSAN=1 test`): TSan tracks the happens-before edges created by the
 * release/acquire pairs, so weakening one of them to relaxed makes it report a data race on
 * the element bytes even on x86, where the hardware would hide the bug. (That experiment was
 * run; see the README.)
 */
#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "eos/compiler.h"
#include "eos/osal.h"
#include "eos/threadsafe_spsc.h"
#include "utest.h"

/* ---- single-threaded behaviour ---------------------------------------------------------- */

TEST(init_rejects_bad_arguments)
{
    eos_threadsafe_spsc_t q;
    uint32_t storage[8];

    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_spsc_init(NULL, storage, sizeof storage, 4));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_spsc_init(&q, NULL, sizeof storage, 4));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_spsc_init(&q, storage, sizeof storage, 0));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_spsc_init(&q, storage, 0, 4));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_spsc_init(&q, storage, 30, 4)); /* not a multiple */
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_spsc_init(&q, storage, 2, 4));  /* capacity 0 */
    /* Capacities that are not powers of two. */
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_spsc_init(&q, storage, 3u * 4u, 4));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_spsc_init(&q, storage, 5u * 4u, 4));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_spsc_init(&q, storage, 6u * 4u, 4));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_spsc_init(&q, storage, 7u * 4u, 4));
    /* Powers of two are accepted. */
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_spsc_init(&q, storage, 1u * 4u, 4));
    EXPECT_EQ_UINT(1u, eos_threadsafe_spsc_capacity(&q));
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_spsc_init(&q, storage, 8u * 4u, 4));
    EXPECT_EQ_UINT(8u, eos_threadsafe_spsc_capacity(&q));
}

TEST(null_arguments_are_rejected)
{
    eos_threadsafe_spsc_t q;
    uint32_t storage[2];
    uint32_t value = 1;
    ASSERT_EQ_INT(EOS_OK, eos_threadsafe_spsc_init(&q, storage, sizeof storage, sizeof value));

    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_spsc_push(NULL, &value));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_spsc_push(&q, NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_spsc_pop(NULL, &value));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_spsc_pop(&q, NULL));
    EXPECT_EQ_UINT(0u, eos_threadsafe_spsc_count(NULL));
    EXPECT_EQ_UINT(0u, eos_threadsafe_spsc_capacity(NULL));
    EXPECT_EQ_UINT(0u, eos_threadsafe_spsc_count(&q));
}

TEST(fifo_order_and_every_slot_is_usable)
{
    eos_threadsafe_spsc_t q;
    uint32_t storage[4];
    uint32_t out = 0;
    ASSERT_EQ_INT(EOS_OK, eos_threadsafe_spsc_init(&q, storage, sizeof storage, sizeof out));

    EXPECT_EQ_INT(EOS_ERR_EMPTY, eos_threadsafe_spsc_pop(&q, &out));
    for (uint32_t v = 1; v <= 4; v++) { /* all 4 slots: no "one slot kept empty" */
        EXPECT_EQ_INT(EOS_OK, eos_threadsafe_spsc_push(&q, &v));
        EXPECT_EQ_UINT(v, eos_threadsafe_spsc_count(&q));
    }
    const uint32_t extra = 99;
    EXPECT_EQ_INT(EOS_ERR_FULL, eos_threadsafe_spsc_push(&q, &extra));
    EXPECT_EQ_UINT(4u, eos_threadsafe_spsc_count(&q));

    for (uint32_t v = 1; v <= 4; v++) {
        EXPECT_EQ_INT(EOS_OK, eos_threadsafe_spsc_pop(&q, &out));
        EXPECT_EQ_UINT(v, out);
    }
    out = 1234;
    EXPECT_EQ_INT(EOS_ERR_EMPTY, eos_threadsafe_spsc_pop(&q, &out));
    EXPECT_EQ_UINT(1234u, out); /* a failed pop leaves the output alone */
}

TEST(capacity_one)
{
    eos_threadsafe_spsc_t q;
    uint8_t storage[1];
    uint8_t out = 0;
    ASSERT_EQ_INT(EOS_OK, eos_threadsafe_spsc_init(&q, storage, sizeof storage, 1));
    for (unsigned i = 0; i < 1000u; i++) {
        const uint8_t in = (uint8_t)i;
        ASSERT_EQ_INT(EOS_OK, eos_threadsafe_spsc_push(&q, &in));
        ASSERT_EQ_INT(EOS_ERR_FULL, eos_threadsafe_spsc_push(&q, &in));
        ASSERT_EQ_UINT(1u, eos_threadsafe_spsc_count(&q));
        ASSERT_EQ_INT(EOS_OK, eos_threadsafe_spsc_pop(&q, &out));
        ASSERT_EQ_UINT(in, out);
        ASSERT_EQ_INT(EOS_ERR_EMPTY, eos_threadsafe_spsc_pop(&q, &out));
    }
}

TEST(counters_wrapping_past_size_max_are_harmless)
{
    /* head and tail are free-running and would need 2^64 pushes to wrap on a 64-bit host, so
     * the test places them just below the wrap by hand (white-box: it writes the two private
     * counters, single-threaded, right after init). Everything must behave as if they had
     * started at 0: full/empty detection, FIFO order and the count. */
    eos_threadsafe_spsc_t q;
    uint32_t storage[4];
    uint32_t out = 0;
    uint32_t next_in = 0;
    uint32_t next_out = 0;
    ASSERT_EQ_INT(EOS_OK, eos_threadsafe_spsc_init(&q, storage, sizeof storage, sizeof out));
    atomic_store(&q.head, SIZE_MAX - 5u);
    atomic_store(&q.tail, SIZE_MAX - 5u);
    EXPECT_EQ_UINT(0u, eos_threadsafe_spsc_count(&q));

    for (int round = 0; round < 6; round++) { /* 6 rounds of 4: crosses the wrap mid-round */
        for (int i = 0; i < 4; i++) {
            ASSERT_EQ_INT(EOS_OK, eos_threadsafe_spsc_push(&q, &next_in));
            next_in++;
        }
        ASSERT_EQ_INT(EOS_ERR_FULL, eos_threadsafe_spsc_push(&q, &next_in));
        ASSERT_EQ_UINT(4u, eos_threadsafe_spsc_count(&q));
        for (int i = 0; i < 4; i++) {
            ASSERT_EQ_INT(EOS_OK, eos_threadsafe_spsc_pop(&q, &out));
            ASSERT_EQ_UINT(next_out, out);
            next_out++;
        }
        ASSERT_EQ_INT(EOS_ERR_EMPTY, eos_threadsafe_spsc_pop(&q, &out));
    }
    EXPECT_TRUE(atomic_load(&q.tail) < 100u); /* it really did wrap */
}

/* Deterministic 32-bit linear congruential generator (constants from Numerical Recipes). */
static uint32_t lcg_next(uint32_t *state)
{
    *state = (*state * 1664525u) + 1013904223u;
    return *state >> 8;
}

TEST(random_operations_match_a_simple_array_model)
{
    enum { CAPACITY = 8, STEPS = 50000 };
    eos_threadsafe_spsc_t q;
    uint16_t storage[CAPACITY];
    uint16_t model[CAPACITY];
    size_t model_count = 0;
    uint32_t rng = 0xBADC0DEu;
    uint16_t next_value = 1;
    ASSERT_EQ_INT(EOS_OK, eos_threadsafe_spsc_init(&q, storage, sizeof storage, sizeof(uint16_t)));

    for (int step = 0; step < STEPS; step++) {
        if ((lcg_next(&rng) % 100u) < 52u) {
            const eos_status_t expected = (model_count < (size_t)CAPACITY) ? EOS_OK : EOS_ERR_FULL;
            ASSERT_EQ_INT(expected, eos_threadsafe_spsc_push(&q, &next_value));
            if (expected == EOS_OK) {
                model[model_count++] = next_value;
            }
            next_value++;
        } else {
            uint16_t out = 0;
            const eos_status_t expected = (model_count > 0u) ? EOS_OK : EOS_ERR_EMPTY;
            ASSERT_EQ_INT(expected, eos_threadsafe_spsc_pop(&q, &out));
            if (expected == EOS_OK) {
                ASSERT_EQ_UINT(model[0], out);
                memmove(&model[0], &model[1], (model_count - 1u) * sizeof model[0]);
                model_count--;
            }
        }
        ASSERT_EQ_UINT(model_count, eos_threadsafe_spsc_count(&q));
    }
}

/* ---- two-thread stress ------------------------------------------------------------------ */

/* 24 bytes, so that a copy is several machine words: if the consumer could ever observe a
 * half-written slot, `a`, `b` and `c` would not agree with each other. */
struct record {
    uint64_t seq;
    uint64_t seq_inverted;
    uint64_t seq_times_3;
};

struct spsc_ctx {
    eos_threadsafe_spsc_t *queue;
    uint64_t items;
    /* results, each written by one thread only */
    uint64_t full_retries;
    uint64_t empty_retries;
    uint64_t torn;       /* records whose three fields disagree */
    uint64_t misordered; /* records that are not exactly the next one */
    uint64_t bad_count;  /* count() above the capacity */
    eos_status_t error;
};

static void spsc_producer_thread(void *arg)
{
    struct spsc_ctx *ctx = (struct spsc_ctx *)arg;
    for (uint64_t seq = 0; seq < ctx->items;) {
        const struct record r = {seq, ~seq, seq * 3u};
        const eos_status_t st = eos_threadsafe_spsc_push(ctx->queue, &r);
        if (st == EOS_OK) {
            seq++;
        } else if (st == EOS_ERR_FULL) {
            ctx->full_retries++;
            eos_osal_yield(); /* let the consumer run; lock-free does not mean "never waits" */
        } else {
            ctx->error = st;
            return;
        }
    }
}

static void spsc_consumer_thread(void *arg)
{
    struct spsc_ctx *ctx = (struct spsc_ctx *)arg;
    const size_t capacity = eos_threadsafe_spsc_capacity(ctx->queue);
    for (uint64_t expected = 0; expected < ctx->items;) {
        struct record r;
        const eos_status_t st = eos_threadsafe_spsc_pop(ctx->queue, &r);
        if (st == EOS_ERR_EMPTY) {
            ctx->empty_retries++;
            eos_osal_yield();
            continue;
        }
        if (st != EOS_OK) {
            ctx->error = st;
            return;
        }
        if ((r.seq_inverted != ~r.seq) || (r.seq_times_3 != (r.seq * 3u))) {
            ctx->torn++;
        }
        if (r.seq != expected) {
            ctx->misordered++;
        }
        if (eos_threadsafe_spsc_count(ctx->queue) > capacity) {
            ctx->bad_count++;
        }
        expected++;
    }
}

/* One producer thread and one consumer thread move `items` records through a queue of
 * `capacity` slots. Every record must arrive exactly once, intact and in order. */
static void run_spsc_stress(size_t capacity, uint64_t items)
{
    static struct record storage[64];
    eos_threadsafe_spsc_t q;
    eos_osal_thread_t producer;
    eos_osal_thread_t consumer;
    /* Separate result structs: the two threads must not write the same object. */
    struct spsc_ctx pctx = {&q, items, 0, 0, 0, 0, 0, EOS_OK};
    struct spsc_ctx cctx = {&q, items, 0, 0, 0, 0, 0, EOS_OK};

    ASSERT_TRUE(capacity <= EOS_ARRAY_LEN(storage));
    ASSERT_EQ_INT(EOS_OK, eos_threadsafe_spsc_init(&q, storage, capacity * sizeof storage[0],
                                                   sizeof storage[0]));
    ASSERT_EQ_INT(EOS_OK, eos_osal_thread_create(&consumer, NULL, spsc_consumer_thread, &cctx));
    ASSERT_EQ_INT(EOS_OK, eos_osal_thread_create(&producer, NULL, spsc_producer_thread, &pctx));
    ASSERT_EQ_INT(EOS_OK, eos_osal_thread_join(&producer));
    ASSERT_EQ_INT(EOS_OK, eos_osal_thread_join(&consumer));

    EXPECT_EQ_INT(EOS_OK, pctx.error);
    EXPECT_EQ_INT(EOS_OK, cctx.error);
    EXPECT_EQ_UINT(0u, cctx.torn);
    EXPECT_EQ_UINT(0u, cctx.misordered);
    EXPECT_EQ_UINT(0u, cctx.bad_count);
    EXPECT_EQ_UINT(0u, eos_threadsafe_spsc_count(&q)); /* everything pushed was popped */
    struct record leftover;
    EXPECT_EQ_INT(EOS_ERR_EMPTY, eos_threadsafe_spsc_pop(&q, &leftover));
}

TEST(stress_two_threads_every_record_once_intact_and_in_order)
{
    run_spsc_stress(16, 200000u);
}

TEST(stress_capacity_one_alternates_strictly)
{
    run_spsc_stress(1, 20000u);
}

TEST(stress_capacity_two)
{
    run_spsc_stress(2, 50000u);
}

int main(void)
{
    RUN_TEST(init_rejects_bad_arguments);
    RUN_TEST(null_arguments_are_rejected);
    RUN_TEST(fifo_order_and_every_slot_is_usable);
    RUN_TEST(capacity_one);
    RUN_TEST(counters_wrapping_past_size_max_are_harmless);
    RUN_TEST(random_operations_match_a_simple_array_model);
    RUN_TEST(stress_two_threads_every_record_once_intact_and_in_order);
    RUN_TEST(stress_capacity_one_alternates_strictly);
    RUN_TEST(stress_capacity_two);
    return UTEST_REPORT();
}

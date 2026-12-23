/**
 * @file test_threadsafe_queue.c
 * @brief Tests of the bounded blocking queue: single-threaded behaviour, timeouts, close
 *        semantics and multi-threaded stress with exactly-once and ordering checks.
 *
 * Rules that keep the multi-threaded tests deterministic:
 *  1. Worker threads never call EXPECT_* (utest.h keeps plain global counters). They record
 *     what they saw in their own context struct; the main thread checks it after join.
 *  2. Outcomes never depend on who runs first. A short sleep before close() only makes the
 *     interesting interleaving (threads already blocked) the usual one.
 *  3. Time is only asserted as a lower bound.
 *  4. A bug that loses a wake-up shows up as a join that never returns; the CTest timeout
 *     turns that into a failure.
 */
#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "eos/compiler.h"
#include "eos/osal.h"
#include "eos/threadsafe_queue.h"
#include "utest.h"

enum { SHORT_TIMEOUT_MS = 20 };

/* ---- single-threaded behaviour ---------------------------------------------------------- */

TEST(init_rejects_bad_arguments)
{
    eos_threadsafe_queue_t q;
    uint32_t storage[4];

    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_queue_init(NULL, storage, sizeof storage, 4));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_queue_init(&q, NULL, sizeof storage, 4));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_queue_init(&q, storage, sizeof storage, 0));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_queue_init(&q, storage, 0, 4));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_queue_init(&q, storage, 15, 4)); /* not a multiple */
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_queue_init(&q, storage, 3, 4));  /* capacity 0 */
#if SIZE_MAX > UINT32_MAX
    /* More elements than the semaphores can count. init never touches the storage, so a
     * claimed size far beyond the real buffer is safe to pass here. */
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_queue_init(&q, storage, (size_t)UINT32_MAX, 1));
#endif
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_queue_destroy(NULL));
}

TEST(null_arguments_are_rejected_everywhere)
{
    eos_threadsafe_queue_t q;
    uint32_t storage[2];
    uint32_t value = 7;
    ASSERT_EQ_INT(EOS_OK, eos_threadsafe_queue_init(&q, storage, sizeof storage, sizeof value));

    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_queue_push(NULL, &value, EOS_OSAL_NO_WAIT));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_queue_push(&q, NULL, EOS_OSAL_NO_WAIT));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_queue_try_push(NULL, &value));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_queue_try_push(&q, NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_queue_pop(NULL, &value, EOS_OSAL_NO_WAIT));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_queue_pop(&q, NULL, EOS_OSAL_NO_WAIT));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_queue_try_pop(NULL, &value));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_queue_try_pop(&q, NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_threadsafe_queue_close(NULL));
    EXPECT_EQ_UINT(0u, eos_threadsafe_queue_count(NULL));
    EXPECT_EQ_UINT(0u, eos_threadsafe_queue_capacity(NULL));
    EXPECT_FALSE(eos_threadsafe_queue_is_closed(NULL));

    /* The rejected calls must not have consumed a slot or an element. */
    EXPECT_EQ_UINT(0u, eos_threadsafe_queue_count(&q));
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_queue_try_push(&q, &value));
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_queue_try_push(&q, &value));
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_queue_destroy(&q));
}

TEST(fifo_order_full_and_empty)
{
    eos_threadsafe_queue_t q;
    uint32_t storage[3];
    uint32_t out = 0;
    ASSERT_EQ_INT(EOS_OK, eos_threadsafe_queue_init(&q, storage, sizeof storage, sizeof out));
    EXPECT_EQ_UINT(3u, eos_threadsafe_queue_capacity(&q));
    EXPECT_FALSE(eos_threadsafe_queue_is_closed(&q));

    EXPECT_EQ_INT(EOS_ERR_EMPTY, eos_threadsafe_queue_try_pop(&q, &out));
    EXPECT_EQ_INT(EOS_ERR_TIMEOUT, eos_threadsafe_queue_pop(&q, &out, EOS_OSAL_NO_WAIT));

    for (uint32_t v = 10; v < 13; v++) {
        EXPECT_EQ_INT(EOS_OK, eos_threadsafe_queue_try_push(&q, &v));
    }
    EXPECT_EQ_UINT(3u, eos_threadsafe_queue_count(&q));
    const uint32_t extra = 99;
    EXPECT_EQ_INT(EOS_ERR_FULL, eos_threadsafe_queue_try_push(&q, &extra));
    EXPECT_EQ_INT(EOS_ERR_TIMEOUT, eos_threadsafe_queue_push(&q, &extra, EOS_OSAL_NO_WAIT));
    EXPECT_EQ_UINT(3u, eos_threadsafe_queue_count(&q));

    for (uint32_t v = 10; v < 13; v++) {
        EXPECT_EQ_INT(EOS_OK, eos_threadsafe_queue_pop(&q, &out, EOS_OSAL_WAIT_FOREVER));
        EXPECT_EQ_UINT(v, out);
    }
    out = 1234;
    EXPECT_EQ_INT(EOS_ERR_EMPTY, eos_threadsafe_queue_try_pop(&q, &out));
    EXPECT_EQ_UINT(1234u, out); /* a failed pop leaves the output alone */
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_queue_destroy(&q));
}

TEST(capacity_one_and_wraparound)
{
    eos_threadsafe_queue_t q;
    uint8_t one_slot[1];
    uint8_t out = 0;
    ASSERT_EQ_INT(EOS_OK, eos_threadsafe_queue_init(&q, one_slot, sizeof one_slot, 1));
    for (unsigned i = 0; i < 1000u; i++) {
        const uint8_t in = (uint8_t)i;
        ASSERT_EQ_INT(EOS_OK, eos_threadsafe_queue_try_push(&q, &in));
        ASSERT_EQ_INT(EOS_ERR_FULL, eos_threadsafe_queue_try_push(&q, &in));
        ASSERT_EQ_INT(EOS_OK, eos_threadsafe_queue_try_pop(&q, &out));
        ASSERT_EQ_UINT(in, out);
        ASSERT_EQ_INT(EOS_ERR_EMPTY, eos_threadsafe_queue_try_pop(&q, &out));
    }
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_queue_destroy(&q));

    /* Capacity 3 with a fill level that hovers at 2: head and tail lap the ring many times. */
    uint16_t three_slots[3];
    uint16_t out16 = 0;
    uint16_t next_in = 0;
    uint16_t next_out = 0;
    ASSERT_EQ_INT(EOS_OK, eos_threadsafe_queue_init(&q, three_slots, sizeof three_slots, 2));
    ASSERT_EQ_INT(EOS_OK, eos_threadsafe_queue_try_push(&q, &next_in));
    next_in++;
    for (unsigned i = 0; i < 1000u; i++) {
        ASSERT_EQ_INT(EOS_OK, eos_threadsafe_queue_try_push(&q, &next_in));
        next_in++;
        ASSERT_EQ_INT(EOS_OK, eos_threadsafe_queue_try_pop(&q, &out16));
        ASSERT_EQ_UINT(next_out, out16);
        next_out++;
    }
    EXPECT_EQ_UINT(1u, eos_threadsafe_queue_count(&q));
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_queue_destroy(&q));
}

struct wide_elem {
    uint64_t id;
    char text[40];
    double reading;
};

TEST(elements_wider_than_a_word_are_copied_whole)
{
    eos_threadsafe_queue_t q;
    struct wide_elem storage[2];
    struct wide_elem in;
    struct wide_elem out;
    ASSERT_EQ_INT(EOS_OK, eos_threadsafe_queue_init(&q, storage, sizeof storage, sizeof in));

    memset(&in, 0, sizeof in); /* also zeroes the padding, so the bytewise compare is fair */
    in.id = UINT64_MAX;
    strcpy(in.text, "a struct travels through the queue");
    in.reading = 21.5;
    ASSERT_EQ_INT(EOS_OK, eos_threadsafe_queue_try_push(&q, &in));
    memset(&in, 0xEE, sizeof in); /* the queue holds a copy, not a reference to `in` */
    ASSERT_EQ_INT(EOS_OK, eos_threadsafe_queue_try_pop(&q, &out));
    EXPECT_EQ_UINT(UINT64_MAX, out.id);
    EXPECT_EQ_STR("a struct travels through the queue", out.text);
    EXPECT_NEAR(21.5, out.reading, 0.0);
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_queue_destroy(&q));
}

/* Deterministic 32-bit linear congruential generator (constants from Numerical Recipes).
 * Unlike rand(), it produces the same sequence on every platform, so a failure reproduces. */
static uint32_t lcg_next(uint32_t *state)
{
    *state = (*state * 1664525u) + 1013904223u;
    return *state >> 8;
}

TEST(random_operations_match_a_simple_array_model)
{
    enum { CAPACITY = 7, STEPS = 50000 };
    eos_threadsafe_queue_t q;
    uint32_t storage[CAPACITY];
    uint32_t model[CAPACITY]; /* model: a plain array shifted on every pop - slow, obviously right */
    size_t model_count = 0;
    uint32_t rng = 0xC0FFEEu;
    uint32_t next_value = 1;
    ASSERT_EQ_INT(EOS_OK, eos_threadsafe_queue_init(&q, storage, sizeof storage, sizeof(uint32_t)));

    for (int step = 0; step < STEPS; step++) {
        if ((lcg_next(&rng) % 100u) < 55u) { /* slightly more pushes: visits "full" often */
            const eos_status_t expected = (model_count < (size_t)CAPACITY) ? EOS_OK : EOS_ERR_FULL;
            ASSERT_EQ_INT(expected, eos_threadsafe_queue_try_push(&q, &next_value));
            if (expected == EOS_OK) {
                model[model_count++] = next_value;
            }
            next_value++;
        } else {
            uint32_t out = 0;
            const eos_status_t expected = (model_count > 0u) ? EOS_OK : EOS_ERR_EMPTY;
            ASSERT_EQ_INT(expected, eos_threadsafe_queue_try_pop(&q, &out));
            if (expected == EOS_OK) {
                ASSERT_EQ_UINT(model[0], out);
                memmove(&model[0], &model[1], (model_count - 1u) * sizeof model[0]);
                model_count--;
            }
        }
        ASSERT_EQ_UINT(model_count, eos_threadsafe_queue_count(&q));
    }
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_queue_destroy(&q));
}

/* ---- timeouts --------------------------------------------------------------------------- */

TEST(timed_pop_and_push_time_out_and_leave_the_queue_usable)
{
    eos_threadsafe_queue_t q;
    uint32_t storage[1];
    uint32_t value = 5;
    uint32_t out = 0;
    ASSERT_EQ_INT(EOS_OK, eos_threadsafe_queue_init(&q, storage, sizeof storage, sizeof value));

    uint32_t start = eos_osal_now_ms();
    EXPECT_EQ_INT(EOS_ERR_TIMEOUT, eos_threadsafe_queue_pop(&q, &out, SHORT_TIMEOUT_MS));
    EXPECT_TRUE(eos_osal_elapsed_ms(start) >= (uint32_t)SHORT_TIMEOUT_MS);

    ASSERT_EQ_INT(EOS_OK, eos_threadsafe_queue_push(&q, &value, SHORT_TIMEOUT_MS)); /* room: no wait */
    start = eos_osal_now_ms();
    EXPECT_EQ_INT(EOS_ERR_TIMEOUT, eos_threadsafe_queue_push(&q, &value, SHORT_TIMEOUT_MS));
    EXPECT_TRUE(eos_osal_elapsed_ms(start) >= (uint32_t)SHORT_TIMEOUT_MS);

    /* The failed attempts must not have disturbed the slot/element accounting. */
    EXPECT_EQ_UINT(1u, eos_threadsafe_queue_count(&q));
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_queue_pop(&q, &out, SHORT_TIMEOUT_MS));
    EXPECT_EQ_UINT(5u, out);
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_queue_try_push(&q, &value));
    EXPECT_EQ_INT(EOS_ERR_FULL, eos_threadsafe_queue_try_push(&q, &value));
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_queue_destroy(&q));
}

/* ---- close: single-threaded ------------------------------------------------------------- */

TEST(close_refuses_pushes_and_lets_the_rest_be_drained_in_order)
{
    eos_threadsafe_queue_t q;
    uint32_t storage[4];
    uint32_t out = 0;
    ASSERT_EQ_INT(EOS_OK, eos_threadsafe_queue_init(&q, storage, sizeof storage, sizeof out));
    for (uint32_t v = 1; v <= 3; v++) {
        ASSERT_EQ_INT(EOS_OK, eos_threadsafe_queue_try_push(&q, &v));
    }

    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_queue_close(&q));
    EXPECT_TRUE(eos_threadsafe_queue_is_closed(&q));
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_queue_close(&q)); /* closing twice is harmless */

    /* There is a free slot, yet every kind of push is refused, and repeatedly. */
    const uint32_t late = 99;
    for (int i = 0; i < 3; i++) {
        EXPECT_EQ_INT(EOS_ERR_CLOSED, eos_threadsafe_queue_try_push(&q, &late));
        EXPECT_EQ_INT(EOS_ERR_CLOSED, eos_threadsafe_queue_push(&q, &late, EOS_OSAL_NO_WAIT));
        EXPECT_EQ_INT(EOS_ERR_CLOSED, eos_threadsafe_queue_push(&q, &late, SHORT_TIMEOUT_MS));
        EXPECT_EQ_INT(EOS_ERR_CLOSED, eos_threadsafe_queue_push(&q, &late, EOS_OSAL_WAIT_FOREVER));
    }
    EXPECT_EQ_UINT(3u, eos_threadsafe_queue_count(&q));

    /* The three queued elements come out in order through every kind of pop ... */
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_queue_try_pop(&q, &out));
    EXPECT_EQ_UINT(1u, out);
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_queue_pop(&q, &out, SHORT_TIMEOUT_MS));
    EXPECT_EQ_UINT(2u, out);
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_queue_pop(&q, &out, EOS_OSAL_WAIT_FOREVER));
    EXPECT_EQ_UINT(3u, out);

    /* ... and then every pop reports "closed", without blocking, as often as asked. */
    for (int i = 0; i < 3; i++) {
        EXPECT_EQ_INT(EOS_ERR_CLOSED, eos_threadsafe_queue_try_pop(&q, &out));
        EXPECT_EQ_INT(EOS_ERR_CLOSED, eos_threadsafe_queue_pop(&q, &out, SHORT_TIMEOUT_MS));
        EXPECT_EQ_INT(EOS_ERR_CLOSED, eos_threadsafe_queue_pop(&q, &out, EOS_OSAL_WAIT_FOREVER));
    }
    EXPECT_EQ_UINT(3u, out); /* untouched by the failed pops */
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_queue_destroy(&q));
}

TEST(close_of_a_full_and_of_an_empty_queue)
{
    eos_threadsafe_queue_t q;
    uint32_t storage[2];
    uint32_t out = 0;

    /* Full at close: the semaphores are at their highest fill here (capacity + 1 units). */
    ASSERT_EQ_INT(EOS_OK, eos_threadsafe_queue_init(&q, storage, sizeof storage, sizeof out));
    for (uint32_t v = 1; v <= 2; v++) {
        ASSERT_EQ_INT(EOS_OK, eos_threadsafe_queue_try_push(&q, &v));
    }
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_queue_close(&q));
    EXPECT_EQ_INT(EOS_ERR_CLOSED, eos_threadsafe_queue_try_push(&q, &out));
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_queue_try_pop(&q, &out));
    EXPECT_EQ_UINT(1u, out);
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_queue_try_pop(&q, &out));
    EXPECT_EQ_UINT(2u, out);
    EXPECT_EQ_INT(EOS_ERR_CLOSED, eos_threadsafe_queue_try_pop(&q, &out));
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_queue_destroy(&q));

    /* Empty at close. */
    ASSERT_EQ_INT(EOS_OK, eos_threadsafe_queue_init(&q, storage, sizeof storage, sizeof out));
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_queue_close(&q));
    EXPECT_EQ_INT(EOS_ERR_CLOSED, eos_threadsafe_queue_try_pop(&q, &out));
    EXPECT_EQ_INT(EOS_ERR_CLOSED, eos_threadsafe_queue_try_push(&q, &out));
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_queue_destroy(&q));
}

/* ---- close: wakes blocked threads ------------------------------------------------------- */

enum { WAITERS = 4 };

struct waiter_ctx {
    eos_threadsafe_queue_t *queue;
    bool push; /* true: block in push; false: block in pop */
    eos_status_t status;
};

static void waiter_thread(void *arg)
{
    struct waiter_ctx *ctx = (struct waiter_ctx *)arg;
    uint32_t value = 777;
    ctx->status = ctx->push
                      ? eos_threadsafe_queue_push(ctx->queue, &value, EOS_OSAL_WAIT_FOREVER)
                      : eos_threadsafe_queue_pop(ctx->queue, &value, EOS_OSAL_WAIT_FOREVER);
}

/* WAITERS threads block forever in push (queue full) or pop (queue empty). close() must make
 * every one of them return EOS_ERR_CLOSED. If the wake-up relay stopped after the first
 * thread, the joins below would never finish. */
static void expect_close_wakes_all(bool push)
{
    eos_threadsafe_queue_t q;
    uint32_t storage[2];
    eos_osal_thread_t threads[WAITERS];
    struct waiter_ctx ctx[WAITERS];

    ASSERT_EQ_INT(EOS_OK, eos_threadsafe_queue_init(&q, storage, sizeof storage, sizeof(uint32_t)));
    if (push) {
        for (uint32_t v = 1; v <= 2; v++) {
            ASSERT_EQ_INT(EOS_OK, eos_threadsafe_queue_try_push(&q, &v)); /* fill it */
        }
    }
    for (size_t i = 0; i < EOS_ARRAY_LEN(threads); i++) {
        ctx[i].queue = &q;
        ctx[i].push = push;
        ctx[i].status = EOS_OK;
        ASSERT_EQ_INT(EOS_OK, eos_osal_thread_create(&threads[i], NULL, waiter_thread, &ctx[i]));
    }
    eos_osal_sleep_ms(SHORT_TIMEOUT_MS); /* let them block; the outcome does not depend on it */
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_queue_close(&q));
    for (size_t i = 0; i < EOS_ARRAY_LEN(threads); i++) {
        ASSERT_EQ_INT(EOS_OK, eos_osal_thread_join(&threads[i]));
        EXPECT_EQ_INT(EOS_ERR_CLOSED, ctx[i].status);
    }

    if (push) {
        /* None of the blocked pushes got in; the two original elements are intact, in order. */
        uint32_t out = 0;
        EXPECT_EQ_UINT(2u, eos_threadsafe_queue_count(&q));
        EXPECT_EQ_INT(EOS_OK, eos_threadsafe_queue_try_pop(&q, &out));
        EXPECT_EQ_UINT(1u, out);
        EXPECT_EQ_INT(EOS_OK, eos_threadsafe_queue_try_pop(&q, &out));
        EXPECT_EQ_UINT(2u, out);
        EXPECT_EQ_INT(EOS_ERR_CLOSED, eos_threadsafe_queue_try_pop(&q, &out));
    }
    EXPECT_EQ_UINT(0u, eos_threadsafe_queue_count(&q));
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_queue_destroy(&q));
}

TEST(close_wakes_every_blocked_pop)
{
    expect_close_wakes_all(false);
}

TEST(close_wakes_every_blocked_push)
{
    expect_close_wakes_all(true);
}

/* ---- multi-threaded stress -------------------------------------------------------------- */

enum { MAX_PRODUCERS = 4, MAX_CONSUMERS = 4, MAX_ITEMS = 5000 };

/* What travels through the queue. `check` is a function of the other two fields; an element
 * assembled from halves of two different pushes (a torn copy) would not satisfy it. */
struct item {
    uint32_t producer;
    uint32_t seq;
    uint32_t check;
};

static uint32_t item_check(uint32_t producer, uint32_t seq)
{
    return (producer * 0x9E3779B1u) ^ (seq * 0x85EBCA6Bu) ^ 0xA5A5A5A5u;
}

/* delivered[p][s] counts how many times element s of producer p came out of the queue.
 * Shared by all consumers, hence atomic. "Exactly once" means every entry ends at 1. */
static atomic_uchar g_delivered[MAX_PRODUCERS][MAX_ITEMS];

struct producer_ctx {
    eos_threadsafe_queue_t *queue;
    uint32_t id;
    uint32_t items;      /* how many to push (upper bound when until_closed) */
    uint32_t timeout_ms; /* EOS_OSAL_WAIT_FOREVER, or a short timeout that is retried */
    bool until_closed;   /* true: EOS_ERR_CLOSED ends the thread normally */
    uint32_t pushed;     /* result: elements accepted by the queue */
    uint32_t timeouts;   /* result: retries */
    eos_status_t error;  /* result: first unexpected status */
};

static void producer_thread(void *arg)
{
    struct producer_ctx *ctx = (struct producer_ctx *)arg;
    while (ctx->pushed < ctx->items) {
        const struct item it = {ctx->id, ctx->pushed, item_check(ctx->id, ctx->pushed)};
        const eos_status_t st = eos_threadsafe_queue_push(ctx->queue, &it, ctx->timeout_ms);
        if (st == EOS_OK) {
            ctx->pushed++;
        } else if ((st == EOS_ERR_TIMEOUT) && (ctx->timeout_ms != EOS_OSAL_WAIT_FOREVER)) {
            ctx->timeouts++; /* full for a while: the same element is offered again */
        } else if ((st == EOS_ERR_CLOSED) && ctx->until_closed) {
            return;
        } else {
            ctx->error = st;
            return;
        }
    }
}

struct consumer_ctx {
    eos_threadsafe_queue_t *queue;
    uint32_t producers;  /* number of producers in this run */
    uint32_t timeout_ms;
    bool strict_order;   /* single consumer: must see seq 0,1,2,... per producer with no gap */
    uint32_t popped;     /* result */
    uint32_t corrupt;    /* result: elements failing the check or out of range */
    uint32_t misordered; /* result: per-producer order violations */
    eos_status_t error;  /* result: first unexpected status */
    int64_t last_seq[MAX_PRODUCERS];
};

static void consumer_thread(void *arg)
{
    struct consumer_ctx *ctx = (struct consumer_ctx *)arg;
    for (;;) {
        struct item it;
        const eos_status_t st = eos_threadsafe_queue_pop(ctx->queue, &it, ctx->timeout_ms);
        if (st == EOS_ERR_CLOSED) {
            return; /* closed AND drained: the normal end */
        }
        if ((st == EOS_ERR_TIMEOUT) && (ctx->timeout_ms != EOS_OSAL_WAIT_FOREVER)) {
            continue;
        }
        if (st != EOS_OK) {
            ctx->error = st;
            return;
        }
        ctx->popped++;
        if ((it.producer >= ctx->producers) || (it.seq >= (uint32_t)MAX_ITEMS) ||
            (it.check != item_check(it.producer, it.seq))) {
            ctx->corrupt++;
            continue;
        }
        /* FIFO per producer. With several consumers each one sees only some of a producer's
         * elements, but still in increasing order; a single consumer sees all of them. */
        const int64_t seq = (int64_t)it.seq;
        const int64_t last = ctx->last_seq[it.producer];
        if (ctx->strict_order ? (seq != (last + 1)) : (seq <= last)) {
            ctx->misordered++;
        }
        ctx->last_seq[it.producer] = seq;
        (void)atomic_fetch_add(&g_delivered[it.producer][it.seq], 1u);
    }
}

struct stress_config {
    uint32_t producers;
    uint32_t consumers;
    uint32_t items_per_producer;
    size_t capacity;
    uint32_t timeout_ms;   /* for both sides */
    bool close_while_busy; /* true: close after a short delay instead of after the producers */
};

/*
 * Run producers and consumers against one queue and check, after everything has stopped:
 *   - no unexpected status, no corrupt element, no order violation;
 *   - every element the queue ACCEPTED was delivered exactly once;
 *   - no element the queue did not accept was delivered.
 */
static void run_stress(const struct stress_config *cfg)
{
    static struct item storage[64];
    eos_threadsafe_queue_t q;
    eos_osal_thread_t producer_threads[MAX_PRODUCERS];
    eos_osal_thread_t consumer_threads[MAX_CONSUMERS];
    struct producer_ctx pctx[MAX_PRODUCERS];
    struct consumer_ctx cctx[MAX_CONSUMERS];

    ASSERT_TRUE((cfg->producers <= (uint32_t)MAX_PRODUCERS) &&
                (cfg->consumers <= (uint32_t)MAX_CONSUMERS) &&
                (cfg->items_per_producer <= (uint32_t)MAX_ITEMS) &&
                (cfg->capacity <= EOS_ARRAY_LEN(storage)));
    for (size_t p = 0; p < (size_t)MAX_PRODUCERS; p++) {
        for (size_t s = 0; s < (size_t)MAX_ITEMS; s++) {
            atomic_store(&g_delivered[p][s], 0u);
        }
    }
    ASSERT_EQ_INT(EOS_OK, eos_threadsafe_queue_init(&q, storage,
                                                    cfg->capacity * sizeof storage[0],
                                                    sizeof storage[0]));

    for (uint32_t c = 0; c < cfg->consumers; c++) {
        memset(&cctx[c], 0, sizeof cctx[c]);
        cctx[c].queue = &q;
        cctx[c].producers = cfg->producers;
        cctx[c].timeout_ms = cfg->timeout_ms;
        cctx[c].strict_order = (cfg->consumers == 1u);
        for (size_t p = 0; p < (size_t)MAX_PRODUCERS; p++) {
            cctx[c].last_seq[p] = -1;
        }
        ASSERT_EQ_INT(EOS_OK, eos_osal_thread_create(&consumer_threads[c], NULL, consumer_thread,
                                                     &cctx[c]));
    }
    for (uint32_t p = 0; p < cfg->producers; p++) {
        memset(&pctx[p], 0, sizeof pctx[p]);
        pctx[p].queue = &q;
        pctx[p].id = p;
        pctx[p].items = cfg->items_per_producer;
        pctx[p].timeout_ms = cfg->timeout_ms;
        pctx[p].until_closed = cfg->close_while_busy;
        ASSERT_EQ_INT(EOS_OK, eos_osal_thread_create(&producer_threads[p], NULL, producer_thread,
                                                     &pctx[p]));
    }

    if (cfg->close_while_busy) {
        eos_osal_sleep_ms(5); /* somewhere in the middle of the traffic; any moment is valid */
        EXPECT_EQ_INT(EOS_OK, eos_threadsafe_queue_close(&q));
    }
    for (uint32_t p = 0; p < cfg->producers; p++) {
        ASSERT_EQ_INT(EOS_OK, eos_osal_thread_join(&producer_threads[p]));
    }
    /* Orderly shutdown: producers are done, so close; consumers drain what is left and stop. */
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_queue_close(&q));
    for (uint32_t c = 0; c < cfg->consumers; c++) {
        ASSERT_EQ_INT(EOS_OK, eos_osal_thread_join(&consumer_threads[c]));
    }

    uint64_t total_pushed = 0;
    uint64_t total_popped = 0;
    for (uint32_t p = 0; p < cfg->producers; p++) {
        EXPECT_EQ_INT(EOS_OK, pctx[p].error);
        if (!cfg->close_while_busy) {
            EXPECT_EQ_UINT(cfg->items_per_producer, pctx[p].pushed);
        }
        total_pushed += pctx[p].pushed;
    }
    for (uint32_t c = 0; c < cfg->consumers; c++) {
        EXPECT_EQ_INT(EOS_OK, cctx[c].error);
        EXPECT_EQ_UINT(0u, cctx[c].corrupt);
        EXPECT_EQ_UINT(0u, cctx[c].misordered);
        total_popped += cctx[c].popped;
    }
    EXPECT_EQ_UINT(total_pushed, total_popped);
    EXPECT_EQ_UINT(0u, eos_threadsafe_queue_count(&q));

    /* Exactly once: accepted elements have count 1, everything else count 0. Collapsed into
     * two totals so that a failure prints two numbers instead of thousands of lines. */
    uint64_t wrong_accepted = 0;
    uint64_t wrong_not_accepted = 0;
    for (uint32_t p = 0; p < (uint32_t)MAX_PRODUCERS; p++) {
        const uint32_t accepted = (p < cfg->producers) ? pctx[p].pushed : 0u;
        for (uint32_t s = 0; s < (uint32_t)MAX_ITEMS; s++) {
            const unsigned times = atomic_load(&g_delivered[p][s]);
            if (s < accepted) {
                wrong_accepted += (times != 1u) ? 1u : 0u;
            } else {
                wrong_not_accepted += (times != 0u) ? 1u : 0u;
            }
        }
    }
    EXPECT_EQ_UINT(0u, wrong_accepted);
    EXPECT_EQ_UINT(0u, wrong_not_accepted);
    EXPECT_EQ_INT(EOS_OK, eos_threadsafe_queue_destroy(&q));
}

TEST(stress_many_producers_many_consumers_exactly_once)
{
    const struct stress_config cfg = {4, 4, MAX_ITEMS, 8, EOS_OSAL_WAIT_FOREVER, false};
    run_stress(&cfg);
}

TEST(stress_many_producers_one_consumer_strict_order_per_producer)
{
    const struct stress_config cfg = {4, 1, MAX_ITEMS, 8, EOS_OSAL_WAIT_FOREVER, false};
    run_stress(&cfg);
}

TEST(stress_one_producer_many_consumers)
{
    const struct stress_config cfg = {1, 4, MAX_ITEMS, 4, EOS_OSAL_WAIT_FOREVER, false};
    run_stress(&cfg);
}

TEST(stress_capacity_one_makes_every_operation_block)
{
    const struct stress_config cfg = {3, 3, 2000, 1, EOS_OSAL_WAIT_FOREVER, false};
    run_stress(&cfg);
}

TEST(stress_with_short_timeouts_and_retries)
{
    /* 1 ms timeouts on a tiny queue: pushes and pops time out and retry all the time. A push
     * that reported a timeout but stored its element anyway would deliver it twice. */
    const struct stress_config cfg = {4, 2, 2000, 2, 1u, false};
    run_stress(&cfg);
}

TEST(stress_close_in_the_middle_loses_and_duplicates_nothing)
{
    /* The producers want to push far more than can pass in 5 ms and are cut off by close().
     * Whatever each of them was told went in (EOS_OK) must come out exactly once. */
    const struct stress_config cfg = {4, 4, MAX_ITEMS, 8, EOS_OSAL_WAIT_FOREVER, true};
    run_stress(&cfg);
    const struct stress_config timed = {4, 4, MAX_ITEMS, 2, 1u, true};
    run_stress(&timed);
}

int main(void)
{
    RUN_TEST(init_rejects_bad_arguments);
    RUN_TEST(null_arguments_are_rejected_everywhere);
    RUN_TEST(fifo_order_full_and_empty);
    RUN_TEST(capacity_one_and_wraparound);
    RUN_TEST(elements_wider_than_a_word_are_copied_whole);
    RUN_TEST(random_operations_match_a_simple_array_model);
    RUN_TEST(timed_pop_and_push_time_out_and_leave_the_queue_usable);
    RUN_TEST(close_refuses_pushes_and_lets_the_rest_be_drained_in_order);
    RUN_TEST(close_of_a_full_and_of_an_empty_queue);
    RUN_TEST(close_wakes_every_blocked_pop);
    RUN_TEST(close_wakes_every_blocked_push);
    RUN_TEST(stress_many_producers_many_consumers_exactly_once);
    RUN_TEST(stress_many_producers_one_consumer_strict_order_per_producer);
    RUN_TEST(stress_one_producer_many_consumers);
    RUN_TEST(stress_capacity_one_makes_every_operation_block);
    RUN_TEST(stress_with_short_timeouts_and_retries);
    RUN_TEST(stress_close_in_the_middle_loses_and_duplicates_nothing);
    return UTEST_REPORT();
}

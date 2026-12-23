/*
 * Two-thread stress test: one producer thread, one consumer thread, no lock.
 *
 * Always built with EOS_RINGBUF_ATOMIC=1 (see CMakeLists.txt) - threads on a multi-core host are
 * exactly the case the atomic indices exist for. Run it under ThreadSanitizer with
 * `make TSAN=1 test`; building this file with EOS_RINGBUF_ATOMIC=0 instead makes ThreadSanitizer
 * report a data race, which is the expected result for the plain build (see the README).
 *
 * The stream is a fixed function of the byte position, so the consumer can check every byte
 * against its position (catches loss, duplication, reordering and corruption) and both sides
 * compute an order-sensitive checksum that must agree at the end. Both threads pick randomly
 * among every API that belongs to their role, so byte, bulk and zero-copy paths all race against
 * each other.
 *
 * Deterministic verdict, no timing assertions: a thread that cannot make progress yields and
 * retries. Needs POSIX threads (pthread.h, sched.h); the library itself does not.
 */
#define _POSIX_C_SOURCE 200809L

#include <pthread.h>
#include <sched.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "eos/ringbuf.h"
#include "utest.h"

#if !EOS_RINGBUF_ATOMIC
#error "test_ringbuf_spsc.c must be compiled with EOS_RINGBUF_ATOMIC=1"
#endif

#define CHUNK_MAX 97u /* odd and unrelated to any capacity, so chunks straddle the wrap point */

/* The byte that belongs at stream position i. */
static uint8_t stream_byte(size_t position)
{
    return (uint8_t)(((position * 31u) ^ (position >> 7)) & 0xFFu);
}

/* FNV-1a step: order-sensitive, so swapped bytes change the result. */
static uint32_t checksum_step(uint32_t sum, uint8_t byte)
{
    return (sum ^ byte) * 16777619u;
}

/*
 * A function, not the EOS_MIN macro: the macro evaluates its arguments twice, and here the
 * arguments are calls with side effects (a random number, a region query that can return a
 * different length the second time because the other thread keeps running).
 */
static size_t min_size(size_t a, size_t b)
{
    return (a < b) ? a : b;
}

static uint32_t xorshift32(uint32_t *state)
{
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

/*
 * Shared between the threads: only `rb`. Every other field is written by exactly one thread and
 * read by main() after pthread_join(), so it needs no synchronisation of its own.
 */
struct stress_run {
    eos_ringbuf_t rb;
    size_t total; /* bytes to push through; set before the threads start */

    uint32_t produced_sum; /* producer thread */
    size_t free_out_of_range;

    uint32_t consumed_sum; /* consumer thread */
    size_t consumed;
    size_t mismatches;
    size_t used_out_of_range;
};

/* ---- producer ----------------------------------------------------------------------------- */

static size_t produce_one(struct stress_run *run, size_t position)
{
    return (eos_ringbuf_put(&run->rb, stream_byte(position)) == EOS_OK) ? 1u : 0u;
}

static size_t produce_bulk(struct stress_run *run, size_t position, size_t want)
{
    uint8_t chunk[CHUNK_MAX];

    for (size_t i = 0; i < want; i++) {
        chunk[i] = stream_byte(position + i);
    }
    return eos_ringbuf_write(&run->rb, chunk, want);
}

static size_t produce_in_place(struct stress_run *run, size_t position, size_t want)
{
    uint8_t *region = NULL;
    size_t count = min_size(want, eos_ringbuf_write_region(&run->rb, &region));

    for (size_t i = 0; i < count; i++) {
        region[i] = stream_byte(position + i);
    }
    return (eos_ringbuf_write_commit(&run->rb, count) == EOS_OK) ? count : 0u;
}

static void *producer_main(void *arg)
{
    struct stress_run *run = arg;
    uint32_t rng = 0x12345678u;
    uint32_t sum = 2166136261u;
    size_t position = 0u;

    while (position < run->total) {
        size_t want = min_size(run->total - position, 1u + (xorshift32(&rng) % CHUNK_MAX));
        size_t done;

        if (eos_ringbuf_free(&run->rb) > eos_ringbuf_capacity(&run->rb)) {
            run->free_out_of_range++;
        }
        switch (xorshift32(&rng) % 3u) {
        case 0u:  done = produce_one(run, position); break;
        case 1u:  done = produce_bulk(run, position, want); break;
        default:  done = produce_in_place(run, position, want); break;
        }
        for (size_t i = 0; i < done; i++) {
            sum = checksum_step(sum, stream_byte(position + i));
        }
        position += done;
        if (done == 0u) {
            (void)sched_yield(); /* full: let the consumer run */
        }
    }
    run->produced_sum = sum;
    return NULL;
}

/* ---- consumer ----------------------------------------------------------------------------- */

/* Check `count` received bytes against the stream and fold them into the checksum. */
static void account(struct stress_run *run, const uint8_t *bytes, size_t count)
{
    for (size_t i = 0; i < count; i++) {
        if (bytes[i] != stream_byte(run->consumed + i)) {
            run->mismatches++;
        }
        run->consumed_sum = checksum_step(run->consumed_sum, bytes[i]);
    }
    run->consumed += count;
}

static size_t consume_one(struct stress_run *run)
{
    uint8_t byte;

    if (eos_ringbuf_get(&run->rb, &byte) != EOS_OK) {
        return 0u;
    }
    account(run, &byte, 1u);
    return 1u;
}

static size_t consume_bulk(struct stress_run *run, size_t want)
{
    uint8_t chunk[CHUNK_MAX];
    size_t count = eos_ringbuf_read(&run->rb, chunk, want);

    account(run, chunk, count);
    return count;
}

static size_t consume_in_place(struct stress_run *run, size_t want)
{
    const uint8_t *region = NULL;
    size_t count = min_size(want, eos_ringbuf_read_region(&run->rb, &region));

    account(run, region, count);
    return (eos_ringbuf_read_commit(&run->rb, count) == EOS_OK) ? count : 0u;
}

static size_t consume_peek_then_skip(struct stress_run *run, size_t want)
{
    uint8_t chunk[CHUNK_MAX];
    size_t count = eos_ringbuf_peek(&run->rb, 0u, chunk, want);

    account(run, chunk, count);
    return eos_ringbuf_skip(&run->rb, count);
}

static void *consumer_main(void *arg)
{
    struct stress_run *run = arg;
    uint32_t rng = 0x9E3779B9u;

    run->consumed_sum = 2166136261u;
    while (run->consumed < run->total) {
        size_t want = 1u + (xorshift32(&rng) % CHUNK_MAX);
        size_t done;

        if (eos_ringbuf_used(&run->rb) > eos_ringbuf_capacity(&run->rb)) {
            run->used_out_of_range++;
        }
        switch (xorshift32(&rng) % 4u) {
        case 0u:  done = consume_one(run); break;
        case 1u:  done = consume_bulk(run, want); break;
        case 2u:  done = consume_in_place(run, want); break;
        default:  done = consume_peek_then_skip(run, want); break;
        }
        if (done == 0u) {
            (void)sched_yield(); /* empty: let the producer run */
        }
    }
    return NULL;
}

/* ---- driver ------------------------------------------------------------------------------- */

static void run_stress(size_t capacity, size_t total)
{
    static uint8_t storage[4096];
    static struct stress_run run;
    pthread_t producer;
    pthread_t consumer;

    ASSERT_TRUE(capacity <= sizeof storage);
    memset(&run, 0, sizeof run);
    run.total = total;
    ASSERT_EQ_INT(EOS_OK, eos_ringbuf_init(&run.rb, storage, capacity));

    ASSERT_EQ_INT(0, pthread_create(&consumer, NULL, consumer_main, &run));
    ASSERT_EQ_INT(0, pthread_create(&producer, NULL, producer_main, &run));
    ASSERT_EQ_INT(0, pthread_join(producer, NULL));
    ASSERT_EQ_INT(0, pthread_join(consumer, NULL));

    EXPECT_EQ_UINT(total, run.consumed);
    EXPECT_EQ_UINT(0u, run.mismatches);
    EXPECT_EQ_UINT(run.produced_sum, run.consumed_sum);
    EXPECT_EQ_UINT(0u, run.free_out_of_range);
    EXPECT_EQ_UINT(0u, run.used_out_of_range);
    EXPECT_TRUE(eos_ringbuf_is_empty(&run.rb));
}

/* Capacity 1 forces a hand-over between the threads for every single byte. */
TEST(stream_survives_capacity_1)
{
    run_stress(1u, 100000u);
}

/* Smaller than a chunk: bulk calls are truncated and wrap almost every time. */
TEST(stream_survives_capacity_64)
{
    run_stress(64u, 2000000u);
}

/* Larger than a chunk: the threads mostly run in parallel on different parts of the array. */
TEST(stream_survives_capacity_4096)
{
    run_stress(4096u, 4000000u);
}

int main(void)
{
    RUN_TEST(stream_survives_capacity_1);
    RUN_TEST(stream_survives_capacity_64);
    RUN_TEST(stream_survives_capacity_4096);
    return UTEST_REPORT();
}

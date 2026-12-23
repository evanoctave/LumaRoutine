/*
 * Concurrency test for eos_mempool's lock callbacks, using POSIX threads and a mutex.
 *
 * Several threads hammer one small pool. Each thread fills the blocks it owns with its own id
 * and verifies them before freeing: if two threads were ever handed the same block, or the free
 * list were corrupted by an unprotected update, a block would contain a foreign byte or the
 * final consistency check would fail. All assertions are on final state and on data the thread
 * owns, never on timing. Under `make TSAN=1 test` ThreadSanitizer additionally reports any
 * access to the pool that is not covered by the mutex.
 *
 * Built only where CMake finds pthreads; the library itself has no thread dependency.
 */
#include <pthread.h>
#include <stdalign.h>
#include <stdint.h>
#include <string.h>

#include "eos/mempool.h"
#include "utest.h"

enum { THREADS = 4, ITERATIONS = 20000, POOL_BLOCKS = 6, HOLD = 3, BLOCK_BYTES = 48 };

static alignas(max_align_t) unsigned char g_storage[EOS_MEMPOOL_BUFFER_SIZE(BLOCK_BYTES, POOL_BLOCKS)];
static eos_mempool_t g_pool;
static pthread_mutex_t g_mutex = PTHREAD_MUTEX_INITIALIZER;

struct worker {
    pthread_t thread;
    unsigned char id;
    uint32_t allocations; /* successful */
    uint32_t refusals;    /* alloc returned NULL: the pool was empty at that moment */
    uint32_t errors;      /* anything that must never happen */
};

static uintptr_t mutex_lock(void *ctx)
{
    (void)pthread_mutex_lock(ctx);
    return 0u; /* a mutex has no state to hand to unlock */
}

static void mutex_unlock(void *ctx, uintptr_t key)
{
    (void)key;
    (void)pthread_mutex_unlock(ctx);
}

static void release(struct worker *w, unsigned char *block)
{
    for (size_t i = 0u; i < (size_t)BLOCK_BYTES; i++) {
        if (block[i] != w->id) {
            w->errors++; /* someone else wrote into a block this thread owns */
            break;
        }
    }
    if (eos_mempool_free(&g_pool, block) != EOS_OK) {
        w->errors++;
    }
}

/* Keep up to HOLD blocks at a time so that the four threads really compete for six blocks. */
static void *worker_main(void *arg)
{
    struct worker *w = arg;
    unsigned char *held[HOLD] = {NULL};

    for (int i = 0; i < ITERATIONS; i++) {
        size_t slot = (size_t)i % (size_t)HOLD;
        if (held[slot] != NULL) {
            release(w, held[slot]);
            held[slot] = NULL;
        }
        unsigned char *block = eos_mempool_alloc(&g_pool);
        if (block == NULL) {
            w->refusals++;
            continue;
        }
        w->allocations++;
        memset(block, w->id, (size_t)BLOCK_BYTES);
        held[slot] = block;
    }
    for (size_t slot = 0u; slot < (size_t)HOLD; slot++) {
        if (held[slot] != NULL) {
            release(w, held[slot]);
        }
    }
    return NULL;
}

TEST(threads_sharing_a_locked_pool_never_see_each_others_blocks)
{
    struct worker workers[THREADS];
    uint32_t allocations = 0u;
    uint32_t refusals = 0u;
    eos_mempool_stats_t stats;

    ASSERT_EQ_INT(EOS_OK, eos_mempool_init(&g_pool, g_storage, sizeof g_storage, BLOCK_BYTES));
    ASSERT_EQ_INT(EOS_OK, eos_mempool_set_lock(&g_pool, mutex_lock, mutex_unlock, &g_mutex));
    ASSERT_EQ_UINT((size_t)POOL_BLOCKS, eos_mempool_capacity(&g_pool));

    for (size_t i = 0u; i < (size_t)THREADS; i++) {
        workers[i] = (struct worker){.id = (unsigned char)(i + 1u)};
        ASSERT_EQ_INT(0, pthread_create(&workers[i].thread, NULL, worker_main, &workers[i]));
    }
    for (size_t i = 0u; i < (size_t)THREADS; i++) {
        ASSERT_EQ_INT(0, pthread_join(workers[i].thread, NULL));
        EXPECT_EQ_UINT(0u, workers[i].errors);
        EXPECT_EQ_UINT((uint32_t)ITERATIONS, workers[i].allocations + workers[i].refusals);
        allocations += workers[i].allocations;
        refusals += workers[i].refusals;
    }

    ASSERT_EQ_INT(EOS_OK, eos_mempool_get_stats(&g_pool, &stats));
    EXPECT_EQ_UINT(0u, stats.in_use);                 /* every block came back */
    EXPECT_EQ_UINT(refusals, stats.alloc_failures);   /* no lost counter updates */
    EXPECT_EQ_UINT(0u, stats.free_errors);
    EXPECT_EQ_UINT(0u, stats.corruptions);
    EXPECT_TRUE(stats.high_water <= (size_t)POOL_BLOCKS);
    EXPECT_TRUE(allocations > 0u);
    EXPECT_EQ_INT(EOS_OK, eos_mempool_check(&g_pool));
}

int main(void)
{
    RUN_TEST(threads_sharing_a_locked_pool_never_see_each_others_blocks);
    return UTEST_REPORT();
}

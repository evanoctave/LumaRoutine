/**
 * @file test_osal.c
 * @brief Tests of the POSIX port through the public API only.
 *
 * Built twice by CMake: once against the normal library and once against a build that forces
 * the CLOCK_REALTIME condition-variable fallback (the path macOS takes).
 *
 * Two rules keep these tests deterministic:
 *  1. utest.h keeps its counters in plain globals, so worker threads never call EXPECT_*. They
 *     record what they saw in a context struct and the main thread checks it after join.
 *  2. Time is only ever asserted as a LOWER bound ("at least 20 ms passed"). Upper bounds
 *     depend on how busy the machine is and would make the test flaky.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "eos/compiler.h"
#include "eos/osal.h"
#include "utest.h"

/* ThreadSanitizer watches pthread mutexes itself: an unlock by a thread that does not hold the
 * mutex makes it print "unlock of an unlocked mutex (or by a wrong thread)" and fail the run -
 * the tool confirming the very misuse these checks provoke on purpose. Under TSan those few
 * deliberate-misuse calls are therefore skipped; every other build makes them. */
#if defined(__SANITIZE_THREAD__) /* gcc */
#define UNDER_TSAN 1
#elif defined(__has_feature) /* clang */
#if __has_feature(thread_sanitizer)
#define UNDER_TSAN 1
#endif
#endif
#ifndef UNDER_TSAN
#define UNDER_TSAN 0
#endif

enum {
    WORKERS = 4,
    ITERATIONS = 20000,
    SHORT_TIMEOUT_MS = 20,
    /* "Long enough that only a hung machine reaches it": used where the timed code path must
     * be exercised but the expected outcome is success. */
    GENEROUS_TIMEOUT_MS = 60000
};

/* ---- mutex ------------------------------------------------------------------------------ */

TEST(mutex_rejects_null)
{
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_osal_mutex_init(NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_osal_mutex_destroy(NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_osal_mutex_lock(NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_osal_mutex_trylock(NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_osal_mutex_unlock(NULL));
}

TEST(mutex_lock_unlock_and_misuse_is_reported)
{
    eos_osal_mutex_t m;
    ASSERT_EQ_INT(EOS_OK, eos_osal_mutex_init(&m));

    if (!UNDER_TSAN) {
        EXPECT_EQ_INT(EOS_ERR_STATE, eos_osal_mutex_unlock(&m)); /* not locked at all */
    }

    EXPECT_EQ_INT(EOS_OK, eos_osal_mutex_lock(&m));
    EXPECT_EQ_INT(EOS_ERR_STATE, eos_osal_mutex_lock(&m));   /* self-deadlock prevented */
    EXPECT_EQ_INT(EOS_ERR_BUSY, eos_osal_mutex_trylock(&m)); /* held, even though by us */
    EXPECT_EQ_INT(EOS_OK, eos_osal_mutex_unlock(&m));

    EXPECT_EQ_INT(EOS_OK, eos_osal_mutex_trylock(&m));
    EXPECT_EQ_INT(EOS_OK, eos_osal_mutex_unlock(&m));
    if (!UNDER_TSAN) {
        EXPECT_EQ_INT(EOS_ERR_STATE, eos_osal_mutex_unlock(&m)); /* one unlock too many */
    }

    EXPECT_EQ_INT(EOS_OK, eos_osal_mutex_destroy(&m));
}

struct foreign_ctx {
    eos_osal_mutex_t *mutex;
    eos_status_t trylock_status;
    eos_status_t unlock_status;
};

static void foreign_thread(void *arg)
{
    struct foreign_ctx *ctx = (struct foreign_ctx *)arg;
    ctx->trylock_status = eos_osal_mutex_trylock(ctx->mutex);
    /* Unlocking somebody else's mutex: see UNDER_TSAN above for why TSan builds skip it. */
    ctx->unlock_status = UNDER_TSAN ? EOS_ERR_STATE : eos_osal_mutex_unlock(ctx->mutex);
}

TEST(mutex_held_by_another_thread_is_busy_and_cannot_be_unlocked)
{
    eos_osal_mutex_t m;
    eos_osal_thread_t t;
    struct foreign_ctx ctx = {&m, EOS_OK, EOS_OK};

    ASSERT_EQ_INT(EOS_OK, eos_osal_mutex_init(&m));
    ASSERT_EQ_INT(EOS_OK, eos_osal_mutex_lock(&m));
    ASSERT_EQ_INT(EOS_OK, eos_osal_thread_create(&t, NULL, foreign_thread, &ctx));
    ASSERT_EQ_INT(EOS_OK, eos_osal_thread_join(&t));

    EXPECT_EQ_INT(EOS_ERR_BUSY, ctx.trylock_status);
    EXPECT_EQ_INT(EOS_ERR_STATE, ctx.unlock_status);

    EXPECT_EQ_INT(EOS_OK, eos_osal_mutex_unlock(&m)); /* the owner still can */
    EXPECT_EQ_INT(EOS_OK, eos_osal_mutex_destroy(&m));
}

struct counter_ctx {
    eos_osal_mutex_t *mutex; /* NULL: use the critical section instead */
    long *counter;           /* deliberately a plain, non-atomic variable */
    eos_status_t first_error;
};

static void counter_thread(void *arg)
{
    struct counter_ctx *ctx = (struct counter_ctx *)arg;
    for (int i = 0; i < ITERATIONS; i++) {
        if (ctx->mutex != NULL) {
            eos_status_t st = eos_osal_mutex_lock(ctx->mutex);
            if ((st != EOS_OK) && (ctx->first_error == EOS_OK)) {
                ctx->first_error = st;
            }
            (*ctx->counter)++;
            st = eos_osal_mutex_unlock(ctx->mutex);
            if ((st != EOS_OK) && (ctx->first_error == EOS_OK)) {
                ctx->first_error = st;
            }
        } else {
            const eos_osal_critical_t outer = eos_osal_critical_enter();
            const eos_osal_critical_t inner = eos_osal_critical_enter(); /* nesting */
            (*ctx->counter)++;
            eos_osal_critical_exit(inner);
            eos_osal_critical_exit(outer);
        }
    }
}

/* WORKERS threads each add ITERATIONS to one plain counter. Without mutual exclusion the
 * read-modify-write sequences interleave and increments are lost (and ThreadSanitizer reports
 * the data race); with it the total is exact. */
static void run_counter_stress(eos_osal_mutex_t *mutex)
{
    long counter = 0;
    eos_osal_thread_t threads[WORKERS];
    struct counter_ctx ctx[WORKERS];

    for (size_t i = 0; i < EOS_ARRAY_LEN(threads); i++) {
        ctx[i].mutex = mutex;
        ctx[i].counter = &counter;
        ctx[i].first_error = EOS_OK;
        ASSERT_EQ_INT(EOS_OK, eos_osal_thread_create(&threads[i], NULL, counter_thread, &ctx[i]));
    }
    for (size_t i = 0; i < EOS_ARRAY_LEN(threads); i++) {
        ASSERT_EQ_INT(EOS_OK, eos_osal_thread_join(&threads[i]));
        EXPECT_EQ_INT(EOS_OK, ctx[i].first_error);
    }
    EXPECT_EQ_INT((long)WORKERS * ITERATIONS, counter);
}

TEST(mutex_provides_mutual_exclusion)
{
    eos_osal_mutex_t m;
    ASSERT_EQ_INT(EOS_OK, eos_osal_mutex_init(&m));
    run_counter_stress(&m);
    EXPECT_EQ_INT(EOS_OK, eos_osal_mutex_destroy(&m));
}

/* ---- semaphore -------------------------------------------------------------------------- */

TEST(sem_rejects_bad_arguments)
{
    eos_osal_sem_t s;
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_osal_sem_init(NULL, 0, 1));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_osal_sem_init(&s, 0, 0)); /* max must be >= 1 */
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_osal_sem_init(&s, 3, 2)); /* initial > max */
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_osal_sem_destroy(NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_osal_sem_give(NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_osal_sem_take(NULL, EOS_OSAL_NO_WAIT));
    EXPECT_EQ_UINT(0u, eos_osal_sem_count(NULL));
}

TEST(sem_counts_between_zero_and_max)
{
    eos_osal_sem_t s;
    ASSERT_EQ_INT(EOS_OK, eos_osal_sem_init(&s, 1, 3));
    EXPECT_EQ_UINT(1u, eos_osal_sem_count(&s));

    EXPECT_EQ_INT(EOS_OK, eos_osal_sem_give(&s));
    EXPECT_EQ_INT(EOS_OK, eos_osal_sem_give(&s));
    EXPECT_EQ_UINT(3u, eos_osal_sem_count(&s));
    EXPECT_EQ_INT(EOS_ERR_OVERFLOW, eos_osal_sem_give(&s)); /* full: rejected, not wrapped */
    EXPECT_EQ_UINT(3u, eos_osal_sem_count(&s));

    EXPECT_EQ_INT(EOS_OK, eos_osal_sem_take(&s, EOS_OSAL_NO_WAIT));
    EXPECT_EQ_INT(EOS_OK, eos_osal_sem_take(&s, EOS_OSAL_WAIT_FOREVER));
    EXPECT_EQ_INT(EOS_OK, eos_osal_sem_take(&s, GENEROUS_TIMEOUT_MS));
    EXPECT_EQ_UINT(0u, eos_osal_sem_count(&s));
    EXPECT_EQ_INT(EOS_ERR_TIMEOUT, eos_osal_sem_take(&s, EOS_OSAL_NO_WAIT));
    EXPECT_EQ_UINT(0u, eos_osal_sem_count(&s)); /* a failed take changes nothing */

    EXPECT_EQ_INT(EOS_OK, eos_osal_sem_destroy(&s));
}

TEST(sem_binary_and_largest_possible_range)
{
    eos_osal_sem_t s;
    ASSERT_EQ_INT(EOS_OK, eos_osal_sem_init(&s, 0, 1));
    EXPECT_EQ_INT(EOS_OK, eos_osal_sem_give(&s));
    EXPECT_EQ_INT(EOS_ERR_OVERFLOW, eos_osal_sem_give(&s));
    EXPECT_EQ_INT(EOS_OK, eos_osal_sem_take(&s, EOS_OSAL_NO_WAIT));
    EXPECT_EQ_INT(EOS_OK, eos_osal_sem_destroy(&s));

    ASSERT_EQ_INT(EOS_OK, eos_osal_sem_init(&s, UINT32_MAX, UINT32_MAX));
    EXPECT_EQ_INT(EOS_ERR_OVERFLOW, eos_osal_sem_give(&s)); /* must not wrap to 0 */
    EXPECT_EQ_UINT(UINT32_MAX, eos_osal_sem_count(&s));
    EXPECT_EQ_INT(EOS_OK, eos_osal_sem_take(&s, EOS_OSAL_NO_WAIT));
    EXPECT_EQ_UINT(UINT32_MAX - 1u, eos_osal_sem_count(&s));
    EXPECT_EQ_INT(EOS_OK, eos_osal_sem_destroy(&s));
}

TEST(sem_timed_take_times_out_no_earlier_than_asked)
{
    eos_osal_sem_t s;
    ASSERT_EQ_INT(EOS_OK, eos_osal_sem_init(&s, 0, 1));

    const uint32_t start = eos_osal_now_ms();
    EXPECT_EQ_INT(EOS_ERR_TIMEOUT, eos_osal_sem_take(&s, SHORT_TIMEOUT_MS));
    EXPECT_TRUE(eos_osal_elapsed_ms(start) >= (uint32_t)SHORT_TIMEOUT_MS);

    /* The semaphore is intact afterwards. */
    EXPECT_EQ_INT(EOS_OK, eos_osal_sem_give(&s));
    EXPECT_EQ_INT(EOS_OK, eos_osal_sem_take(&s, SHORT_TIMEOUT_MS));
    EXPECT_EQ_INT(EOS_OK, eos_osal_sem_destroy(&s));
}

TEST(sem_longest_finite_timeout_does_not_overflow)
{
    /* 0xFFFFFFFE ms is 49.7 days. If the deadline arithmetic overflowed, the take would see a
     * deadline in the past and report a timeout although a unit is available / arrives. */
    eos_osal_sem_t s;
    ASSERT_EQ_INT(EOS_OK, eos_osal_sem_init(&s, 1, 1));
    EXPECT_EQ_INT(EOS_OK, eos_osal_sem_take(&s, EOS_OSAL_TIMEOUT_MAX_MS));
    EXPECT_EQ_INT(EOS_OK, eos_osal_sem_destroy(&s));
}

struct giver_ctx {
    eos_osal_sem_t *sem;
    uint32_t delay_ms;
    int gives;
    eos_status_t first_error;
};

static void giver_thread(void *arg)
{
    struct giver_ctx *ctx = (struct giver_ctx *)arg;
    eos_osal_sleep_ms(ctx->delay_ms);
    for (int i = 0; i < ctx->gives; i++) {
        const eos_status_t st = eos_osal_sem_give(ctx->sem);
        if ((st != EOS_OK) && (ctx->first_error == EOS_OK)) {
            ctx->first_error = st;
        }
    }
}

/* A take that starts on an empty semaphore must complete when another thread gives. The
 * outcome does not depend on who runs first: if the giver wins the race the taker simply does
 * not have to wait. The short delay only makes the interesting interleaving the common one. */
static void expect_take_is_woken_by_give(uint32_t timeout_ms)
{
    eos_osal_sem_t s;
    eos_osal_thread_t t;
    struct giver_ctx ctx = {&s, 10u, 1, EOS_OK};

    ASSERT_EQ_INT(EOS_OK, eos_osal_sem_init(&s, 0, 1));
    ASSERT_EQ_INT(EOS_OK, eos_osal_thread_create(&t, NULL, giver_thread, &ctx));
    EXPECT_EQ_INT(EOS_OK, eos_osal_sem_take(&s, timeout_ms));
    ASSERT_EQ_INT(EOS_OK, eos_osal_thread_join(&t));
    EXPECT_EQ_INT(EOS_OK, ctx.first_error);
    EXPECT_EQ_UINT(0u, eos_osal_sem_count(&s));
    EXPECT_EQ_INT(EOS_OK, eos_osal_sem_destroy(&s));
}

TEST(sem_take_is_woken_by_give_from_another_thread)
{
    expect_take_is_woken_by_give(EOS_OSAL_WAIT_FOREVER);
    expect_take_is_woken_by_give(GENEROUS_TIMEOUT_MS);
    expect_take_is_woken_by_give(EOS_OSAL_TIMEOUT_MAX_MS);
}

struct taker_ctx {
    eos_osal_sem_t *sem;
    uint32_t timeout_ms;
    long wanted; /* number of successful takes this thread must make */
    long taken;
    long timeouts;
    eos_status_t first_error;
};

static void taker_thread(void *arg)
{
    struct taker_ctx *ctx = (struct taker_ctx *)arg;
    while (ctx->taken < ctx->wanted) {
        const eos_status_t st = eos_osal_sem_take(ctx->sem, ctx->timeout_ms);
        if (st == EOS_OK) {
            ctx->taken++;
        } else if (st == EOS_ERR_TIMEOUT) {
            ctx->timeouts++; /* legal: the givers were simply slower; try again */
        } else {
            ctx->first_error = st;
            return;
        }
    }
}

static void destroy_test_waiter(void *arg)
{
    (void)eos_osal_sem_take((eos_osal_sem_t *)arg, EOS_OSAL_WAIT_FOREVER);
}

TEST(sem_destroy_with_a_blocked_waiter_is_refused)
{
    eos_osal_sem_t s;
    eos_osal_thread_t waiter;
    ASSERT_EQ_INT(EOS_OK, eos_osal_sem_init(&s, 0u, 1u));
    ASSERT_EQ_INT(EOS_OK, eos_osal_thread_create(&waiter, NULL, destroy_test_waiter, &s));

    /* White box: there is no public way to ask "is somebody blocked?", so the test reads the
     * private counter, under its lock, until the waiter has arrived. No guessed delays. */
    uint32_t waiters = 0u;
    while (waiters == 0u) {
        (void)pthread_mutex_lock(&s.lock);
        waiters = s.waiters;
        (void)pthread_mutex_unlock(&s.lock);
        eos_osal_yield();
    }
    EXPECT_EQ_INT(EOS_ERR_BUSY, eos_osal_sem_destroy(&s));
    EXPECT_EQ_INT(EOS_OK, eos_osal_sem_give(&s)); /* still usable: releases the waiter */
    EXPECT_EQ_INT(EOS_OK, eos_osal_thread_join(&waiter));
    EXPECT_EQ_INT(EOS_OK, eos_osal_sem_destroy(&s));
}

TEST(sem_every_waiter_is_woken)
{
    /* WORKERS threads block on an empty semaphore; WORKERS gives must release all of them.
     * A give that failed to wake a waiter would leave a thread blocked and the join would
     * hang (the CTest timeout turns that into a failure). */
    eos_osal_sem_t s;
    eos_osal_thread_t threads[WORKERS];
    struct taker_ctx ctx[WORKERS];

    ASSERT_EQ_INT(EOS_OK, eos_osal_sem_init(&s, 0, WORKERS));
    for (size_t i = 0; i < EOS_ARRAY_LEN(threads); i++) {
        ctx[i] = (struct taker_ctx){&s, EOS_OSAL_WAIT_FOREVER, 1, 0, 0, EOS_OK};
        ASSERT_EQ_INT(EOS_OK, eos_osal_thread_create(&threads[i], NULL, taker_thread, &ctx[i]));
    }
    eos_osal_sleep_ms(10); /* let them reach the wait; correctness does not depend on it */
    for (size_t i = 0; i < EOS_ARRAY_LEN(threads); i++) {
        EXPECT_EQ_INT(EOS_OK, eos_osal_sem_give(&s));
    }
    for (size_t i = 0; i < EOS_ARRAY_LEN(threads); i++) {
        ASSERT_EQ_INT(EOS_OK, eos_osal_thread_join(&threads[i]));
        EXPECT_EQ_INT(EOS_OK, ctx[i].first_error);
        EXPECT_EQ_INT(1, ctx[i].taken);
    }
    EXPECT_EQ_UINT(0u, eos_osal_sem_count(&s));
    EXPECT_EQ_INT(EOS_OK, eos_osal_sem_destroy(&s));
}

struct stress_giver_ctx {
    eos_osal_sem_t *sem;
    long to_give;
    long overflows;
    eos_status_t first_error;
};

static void stress_giver_thread(void *arg)
{
    struct stress_giver_ctx *ctx = (struct stress_giver_ctx *)arg;
    long given = 0;
    while (given < ctx->to_give) {
        const eos_status_t st = eos_osal_sem_give(ctx->sem);
        if (st == EOS_OK) {
            given++;
        } else if (st == EOS_ERR_OVERFLOW) {
            ctx->overflows++; /* at the ceiling: let the takers catch up */
            eos_osal_yield();
        } else {
            ctx->first_error = st;
            return;
        }
    }
}

TEST(sem_units_are_conserved_under_contention)
{
    /* Givers add exactly WORKERS * ITERATIONS units to a semaphore with a small ceiling;
     * takers (using the timed path with a 1 ms timeout) must receive exactly that many. A lost
     * wake-up hangs the test; a lost or duplicated unit breaks the final count of 0. */
    eos_osal_sem_t s;
    eos_osal_thread_t givers[WORKERS];
    eos_osal_thread_t takers[WORKERS];
    struct stress_giver_ctx gctx[WORKERS];
    struct taker_ctx tctx[WORKERS];

    ASSERT_EQ_INT(EOS_OK, eos_osal_sem_init(&s, 0, 3));
    for (size_t i = 0; i < EOS_ARRAY_LEN(takers); i++) {
        tctx[i] = (struct taker_ctx){&s, 1u, ITERATIONS, 0, 0, EOS_OK};
        ASSERT_EQ_INT(EOS_OK, eos_osal_thread_create(&takers[i], NULL, taker_thread, &tctx[i]));
    }
    for (size_t i = 0; i < EOS_ARRAY_LEN(givers); i++) {
        gctx[i] = (struct stress_giver_ctx){&s, ITERATIONS, 0, EOS_OK};
        ASSERT_EQ_INT(EOS_OK,
                      eos_osal_thread_create(&givers[i], NULL, stress_giver_thread, &gctx[i]));
    }
    long total_taken = 0;
    for (size_t i = 0; i < EOS_ARRAY_LEN(givers); i++) {
        ASSERT_EQ_INT(EOS_OK, eos_osal_thread_join(&givers[i]));
        EXPECT_EQ_INT(EOS_OK, gctx[i].first_error);
    }
    for (size_t i = 0; i < EOS_ARRAY_LEN(takers); i++) {
        ASSERT_EQ_INT(EOS_OK, eos_osal_thread_join(&takers[i]));
        EXPECT_EQ_INT(EOS_OK, tctx[i].first_error);
        total_taken += tctx[i].taken;
    }
    EXPECT_EQ_INT((long)WORKERS * ITERATIONS, total_taken);
    EXPECT_EQ_UINT(0u, eos_osal_sem_count(&s));
    EXPECT_EQ_INT(EOS_OK, eos_osal_sem_destroy(&s));
}

/* ---- thread ----------------------------------------------------------------------------- */

static void store_42(void *arg)
{
    *(int *)arg = 42;
}

TEST(thread_runs_entry_with_argument_and_keeps_its_name)
{
    eos_osal_thread_t t;
    int value = 0;

    ASSERT_EQ_INT(EOS_OK, eos_osal_thread_create(&t, NULL, store_42, &value));
    EXPECT_EQ_STR("eos", eos_osal_thread_name(&t));
    ASSERT_EQ_INT(EOS_OK, eos_osal_thread_join(&t));
    EXPECT_EQ_INT(42, value); /* join is a synchronisation point: the write is visible */

    const eos_osal_thread_attr_t attr = {"sensor", 0u, EOS_OSAL_PRIORITY_MAX};
    value = 0;
    ASSERT_EQ_INT(EOS_OK, eos_osal_thread_create(&t, &attr, store_42, &value));
    EXPECT_EQ_STR("sensor", eos_osal_thread_name(&t));
    ASSERT_EQ_INT(EOS_OK, eos_osal_thread_join(&t));
    EXPECT_EQ_INT(42, value);

    EXPECT_EQ_STR("", eos_osal_thread_name(NULL));
}

TEST(thread_rejects_bad_arguments)
{
    eos_osal_thread_t t;
    int value = 0;
    const eos_osal_thread_attr_t bad_priority = {NULL, 0u, (uint8_t)(EOS_OSAL_PRIORITY_MAX + 1u)};
    const eos_osal_thread_attr_t absurd_stack = {NULL, SIZE_MAX, EOS_OSAL_PRIORITY_DEFAULT};

    EXPECT_EQ_INT(EOS_ERR_ARG, eos_osal_thread_create(NULL, NULL, store_42, &value));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_osal_thread_create(&t, NULL, NULL, &value));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_osal_thread_create(&t, &bad_priority, store_42, &value));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_osal_thread_create(&t, &absurd_stack, store_42, &value));
    EXPECT_EQ_INT(0, value); /* none of them ran */
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_osal_thread_join(NULL));
}

TEST(thread_stack_size_hint_is_accepted_from_tiny_to_large)
{
    /* 1 byte is a nonsensical host stack: the port must raise it to something that works
     * rather than fail or crash. 1 MiB + 1 checks the round-up to a page multiple. */
    static const size_t sizes[] = {1u, 512u, 65536u, (1024u * 1024u) + 1u};
    for (size_t i = 0; i < EOS_ARRAY_LEN(sizes); i++) {
        eos_osal_thread_t t;
        int value = 0;
        const eos_osal_thread_attr_t attr = {"stack", sizes[i], EOS_OSAL_PRIORITY_MIN};
        ASSERT_EQ_INT(EOS_OK, eos_osal_thread_create(&t, &attr, store_42, &value));
        ASSERT_EQ_INT(EOS_OK, eos_osal_thread_join(&t));
        EXPECT_EQ_INT(42, value);
    }
}

TEST(thread_join_twice_or_without_create_is_an_error)
{
    eos_osal_thread_t never_created = {0};
    EXPECT_EQ_INT(EOS_ERR_STATE, eos_osal_thread_join(&never_created));

    eos_osal_thread_t t;
    int value = 0;
    ASSERT_EQ_INT(EOS_OK, eos_osal_thread_create(&t, NULL, store_42, &value));
    EXPECT_EQ_INT(EOS_OK, eos_osal_thread_join(&t));
    EXPECT_EQ_INT(EOS_ERR_STATE, eos_osal_thread_join(&t));
}

struct self_join_ctx {
    eos_osal_thread_t thread;
    eos_osal_sem_t created;   /* given by main once eos_osal_thread_create() has returned */
    eos_osal_sem_t attempted; /* given by the thread once its self-join has returned */
    eos_status_t status;
};

static void self_join_thread(void *arg)
{
    struct self_join_ctx *ctx = (struct self_join_ctx *)arg;
    /* The handle is written by the creating thread, possibly after this thread has started.
     * Reading it before create() has returned would be a data race - a classic one. */
    (void)eos_osal_sem_take(&ctx->created, EOS_OSAL_WAIT_FOREVER);
    ctx->status = eos_osal_thread_join(&ctx->thread);
    (void)eos_osal_sem_give(&ctx->attempted);
}

TEST(thread_joining_itself_is_reported_not_deadlocked)
{
    struct self_join_ctx ctx;
    ctx.status = EOS_OK;
    ASSERT_EQ_INT(EOS_OK, eos_osal_sem_init(&ctx.created, 0, 1));
    ASSERT_EQ_INT(EOS_OK, eos_osal_sem_init(&ctx.attempted, 0, 1));
    ASSERT_EQ_INT(EOS_OK, eos_osal_thread_create(&ctx.thread, NULL, self_join_thread, &ctx));
    ASSERT_EQ_INT(EOS_OK, eos_osal_sem_give(&ctx.created));
    /* Two joins of one thread must never overlap, so main waits for the thread's own attempt
     * to be over before it joins for real. */
    ASSERT_EQ_INT(EOS_OK, eos_osal_sem_take(&ctx.attempted, EOS_OSAL_WAIT_FOREVER));
    ASSERT_EQ_INT(EOS_OK, eos_osal_thread_join(&ctx.thread));
    EXPECT_EQ_INT(EOS_ERR_STATE, ctx.status);
    EXPECT_EQ_INT(EOS_OK, eos_osal_sem_destroy(&ctx.created));
    EXPECT_EQ_INT(EOS_OK, eos_osal_sem_destroy(&ctx.attempted));
}

/* ---- time ------------------------------------------------------------------------------- */

TEST(clock_is_monotonic_and_sleep_lasts_at_least_as_long_as_asked)
{
    uint32_t previous = eos_osal_now_ms();
    for (int i = 0; i < 1000; i++) {
        const uint32_t now = eos_osal_now_ms();
        /* Wrap-safe "now is not before previous": the forward distance is small. */
        EXPECT_TRUE((uint32_t)(now - previous) < 0x80000000u);
        previous = now;
    }

    const uint32_t start = eos_osal_now_ms();
    eos_osal_sleep_ms(SHORT_TIMEOUT_MS);
    EXPECT_TRUE(eos_osal_elapsed_ms(start) >= (uint32_t)SHORT_TIMEOUT_MS);

    eos_osal_sleep_ms(0); /* must return */
    eos_osal_yield();     /* must return */
}

/* ---- critical section ------------------------------------------------------------------- */

TEST(critical_sections_nest_and_exclude_each_other)
{
    const eos_osal_critical_t a = eos_osal_critical_enter();
    const eos_osal_critical_t b = eos_osal_critical_enter(); /* would deadlock if not nestable */
    eos_osal_critical_exit(b);
    eos_osal_critical_exit(a);

    run_counter_stress(NULL);
}

int main(void)
{
    RUN_TEST(mutex_rejects_null);
    RUN_TEST(mutex_lock_unlock_and_misuse_is_reported);
    RUN_TEST(mutex_held_by_another_thread_is_busy_and_cannot_be_unlocked);
    RUN_TEST(mutex_provides_mutual_exclusion);
    RUN_TEST(sem_rejects_bad_arguments);
    RUN_TEST(sem_counts_between_zero_and_max);
    RUN_TEST(sem_binary_and_largest_possible_range);
    RUN_TEST(sem_timed_take_times_out_no_earlier_than_asked);
    RUN_TEST(sem_longest_finite_timeout_does_not_overflow);
    RUN_TEST(sem_take_is_woken_by_give_from_another_thread);
    RUN_TEST(sem_destroy_with_a_blocked_waiter_is_refused);
    RUN_TEST(sem_every_waiter_is_woken);
    RUN_TEST(sem_units_are_conserved_under_contention);
    RUN_TEST(thread_runs_entry_with_argument_and_keeps_its_name);
    RUN_TEST(thread_rejects_bad_arguments);
    RUN_TEST(thread_stack_size_hint_is_accepted_from_tiny_to_large);
    RUN_TEST(thread_join_twice_or_without_create_is_an_error);
    RUN_TEST(thread_joining_itself_is_reported_not_deadlocked);
    RUN_TEST(clock_is_monotonic_and_sleep_lasts_at_least_as_long_as_asked);
    RUN_TEST(critical_sections_nest_and_exclude_each_other);
    return UTEST_REPORT();
}

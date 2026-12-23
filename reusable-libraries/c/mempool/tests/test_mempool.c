/*
 * Unit tests for eos_mempool.
 *
 * This one source file is built four times (see CMakeLists.txt): once per combination of
 * EOS_MEMPOOL_DOUBLE_FREE_CHECK and EOS_MEMPOOL_POISON. Tests whose expectation depends on the
 * configuration say so with #if; everything else must hold in all four builds.
 */
#include <stdalign.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "eos/mempool.h"
#include "utest.h"

#define CHECKED EOS_MEMPOOL_DOUBLE_FREE_CHECK
#define POISONED EOS_MEMPOOL_POISON

#define ALIGN EOS_MEMPOOL_ALIGN
#define LINK_SIZE sizeof(void *)

/* Aligned scratch storage shared by the tests (each test re-initializes its pool). */
#define STORAGE_SIZE 8192u
static alignas(max_align_t) unsigned char g_storage[STORAGE_SIZE];

/* ---- helpers ---------------------------------------------------------------------------- */

static bool is_aligned(const void *p)
{
    return ((uintptr_t)p % ALIGN) == 0u;
}

/* Reference model for the capacity: try every count, keep the largest that fits. */
static size_t model_capacity(size_t usable, size_t rounded_block)
{
    size_t best = 0u;
    for (size_t n = 1u; (n * rounded_block) <= usable; n++) {
        if (((n * rounded_block) + EOS_MEMPOOL_BITMAP_BYTES(n)) <= usable) {
            best = n;
        }
    }
    return best;
}

static eos_mempool_stats_t stats_of(eos_mempool_t *pool)
{
    eos_mempool_stats_t s;
    memset(&s, 0xFF, sizeof s);
    EXPECT_EQ_INT(EOS_OK, eos_mempool_get_stats(pool, &s));
    return s;
}

/* Small deterministic PRNG (xorshift32) so the randomized test is identical on every host. */
static uint32_t g_rng_state;

static uint32_t rng_next(void)
{
    uint32_t x = g_rng_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g_rng_state = x;
    return x;
}

/* ---- configuration ---------------------------------------------------------------------- */

TEST(features_report_the_build_configuration)
{
    unsigned expected = 0u;
#if CHECKED
    expected |= EOS_MEMPOOL_FEATURE_DOUBLE_FREE_CHECK;
#endif
#if POISONED
    expected |= EOS_MEMPOOL_FEATURE_POISON;
#endif
    EXPECT_EQ_UINT(expected, eos_mempool_features());
}

/* ---- init: arguments -------------------------------------------------------------------- */

TEST(init_rejects_null_and_zero_arguments)
{
    eos_mempool_t pool;
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_mempool_init(NULL, g_storage, STORAGE_SIZE, 16u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_mempool_init(&pool, NULL, STORAGE_SIZE, 16u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_mempool_init(&pool, g_storage, 0u, 16u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_mempool_init(&pool, g_storage, STORAGE_SIZE, 0u));
}

TEST(init_rejects_block_sizes_that_would_overflow)
{
    eos_mempool_t pool;
    EXPECT_EQ_INT(EOS_ERR_OVERFLOW, eos_mempool_init(&pool, g_storage, STORAGE_SIZE, SIZE_MAX));
    EXPECT_EQ_INT(EOS_ERR_OVERFLOW,
                  eos_mempool_init(&pool, g_storage, STORAGE_SIZE, EOS_MEMPOOL_MAX_BLOCK_SIZE + 1u));
    /* The largest accepted size is merely too big for this buffer. */
    EXPECT_EQ_INT(EOS_ERR_NOMEM,
                  eos_mempool_init(&pool, g_storage, STORAGE_SIZE, EOS_MEMPOOL_MAX_BLOCK_SIZE));
}

TEST(init_rejects_a_buffer_too_small_for_one_block)
{
    eos_mempool_t pool;
    size_t one = EOS_MEMPOOL_BUFFER_SIZE(1u, 1u); /* exactly one smallest block (+ bitmap byte) */

    EXPECT_EQ_INT(EOS_ERR_NOMEM, eos_mempool_init(&pool, g_storage, 1u, 1u));
    EXPECT_EQ_INT(EOS_ERR_NOMEM, eos_mempool_init(&pool, g_storage, one - 1u, 1u));
    EXPECT_EQ_INT(EOS_OK, eos_mempool_init(&pool, g_storage, one, 1u));
    EXPECT_EQ_UINT(1u, eos_mempool_capacity(&pool));

    /* A misaligned buffer no longer than its own padding has no usable byte at all. */
    for (size_t bytes = 1u; bytes < ALIGN; bytes++) {
        EXPECT_EQ_INT(EOS_ERR_NOMEM, eos_mempool_init(&pool, g_storage + 1u, bytes, 1u));
    }
    /* ...and the same buffer size that worked above is one block short when misaligned. */
    EXPECT_EQ_INT(EOS_ERR_NOMEM, eos_mempool_init(&pool, g_storage + 1u, one, 1u));
}

TEST(failed_init_leaves_the_pool_object_untouched)
{
    eos_mempool_t pool;
    eos_mempool_t before;

    memset(&pool, 0xA5, sizeof pool);
    memcpy(&before, &pool, sizeof pool);
    EXPECT_EQ_INT(EOS_ERR_NOMEM, eos_mempool_init(&pool, g_storage, 1u, 64u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_mempool_init(&pool, g_storage, STORAGE_SIZE, 0u));
    EXPECT_EQ_MEM(&before, &pool, sizeof pool);
}

/* ---- init: geometry --------------------------------------------------------------------- */

TEST(block_size_is_rounded_to_pointer_size_and_max_alignment)
{
    for (size_t requested = 1u; requested <= 200u; requested++) {
        eos_mempool_t pool;
        ASSERT_EQ_INT(EOS_OK, eos_mempool_init(&pool, g_storage, STORAGE_SIZE, requested));
        size_t real = eos_mempool_block_size(&pool);
        size_t needed = (requested > LINK_SIZE) ? requested : LINK_SIZE;

        EXPECT_EQ_UINT(EOS_MEMPOOL_BLOCK_SIZE(requested), real); /* macro and code agree */
        EXPECT_TRUE(real >= needed);
        EXPECT_EQ_UINT(0u, real % ALIGN);
        EXPECT_TRUE((real - needed) < ALIGN); /* the smallest such multiple, no more */
    }
}

TEST(sizing_macro_yields_exactly_the_requested_count)
{
    static const size_t sizes[] = {1u, 8u, 24u, 100u};
    static const size_t counts[] = {1u, 2u, 7u, 8u, 9u, 16u, 17u, 64u};

    for (size_t i = 0u; i < EOS_ARRAY_LEN(sizes); i++) {
        for (size_t j = 0u; j < EOS_ARRAY_LEN(counts); j++) {
            eos_mempool_t pool;
            size_t bytes = EOS_MEMPOOL_BUFFER_SIZE(sizes[i], counts[j]);
            ASSERT_TRUE(bytes <= STORAGE_SIZE);

            ASSERT_EQ_INT(EOS_OK, eos_mempool_init(&pool, g_storage, bytes, sizes[i]));
            EXPECT_EQ_UINT(counts[j], eos_mempool_capacity(&pool));

            /* One byte less must cost one block (or the whole pool when it only had one). */
            eos_status_t st = eos_mempool_init(&pool, g_storage, bytes - 1u, sizes[i]);
            if (counts[j] == 1u) {
                EXPECT_EQ_INT(EOS_ERR_NOMEM, st);
            } else {
                EXPECT_EQ_INT(EOS_OK, st);
                EXPECT_EQ_UINT(counts[j] - 1u, eos_mempool_capacity(&pool));
            }
        }
    }
}

TEST(capacity_is_the_maximum_that_fits_for_every_buffer_size)
{
    static const size_t sizes[] = {1u, 24u, 40u};

    for (size_t i = 0u; i < EOS_ARRAY_LEN(sizes); i++) {
        size_t rounded = EOS_MEMPOOL_BLOCK_SIZE(sizes[i]);
        for (size_t bytes = 1u; bytes <= 2000u; bytes++) {
            eos_mempool_t pool;
            size_t expected = model_capacity(bytes, rounded);
            eos_status_t st = eos_mempool_init(&pool, g_storage, bytes, sizes[i]);

            if (expected == 0u) {
                EXPECT_EQ_INT(EOS_ERR_NOMEM, st);
            } else {
                ASSERT_EQ_INT(EOS_OK, st);
                ASSERT_EQ_UINT(expected, eos_mempool_capacity(&pool));
            }
        }
    }
}

TEST(unaligned_buffer_is_padded_and_blocks_stay_inside_it)
{
    const size_t bytes = 500u;

    for (size_t offset = 0u; offset < (2u * ALIGN); offset++) {
        eos_mempool_t pool;
        unsigned char *buffer = g_storage + offset;
        size_t padding = (ALIGN - (offset % ALIGN)) % ALIGN;
        size_t rounded = EOS_MEMPOOL_BLOCK_SIZE(24u);

        ASSERT_EQ_INT(EOS_OK, eos_mempool_init(&pool, buffer, bytes, 24u));
        ASSERT_EQ_UINT(model_capacity(bytes - padding, rounded), eos_mempool_capacity(&pool));

        for (size_t i = 0u; i < eos_mempool_capacity(&pool); i++) {
            unsigned char *block = eos_mempool_alloc(&pool);
            ASSERT_NOT_NULL(block);
            EXPECT_TRUE(is_aligned(block));
            EXPECT_TRUE(block >= buffer);
            EXPECT_TRUE((block + rounded) <= (buffer + bytes));
        }
        EXPECT_NULL(eos_mempool_alloc(&pool));
    }
}

/*
 * The pool must write only inside [buffer, buffer + buffer_size), and a caller that fills its
 * blocks completely must not be able to damage the pool's own bookkeeping (the bitmap sits right
 * behind the last block).
 */
TEST(pool_and_full_blocks_do_not_write_outside_their_memory)
{
    enum { GUARD = 64, BYTES = 777 };
    eos_mempool_t pool;
    unsigned char *buffer = g_storage + GUARD;
    void *held[BYTES / 8];

    memset(g_storage, 0x5A, STORAGE_SIZE);
    ASSERT_EQ_INT(EOS_OK, eos_mempool_init(&pool, buffer, BYTES, 20u));
    size_t capacity = eos_mempool_capacity(&pool);
    size_t block_size = eos_mempool_block_size(&pool);
    ASSERT_TRUE(capacity <= EOS_ARRAY_LEN(held));

    for (int round = 0; round < 3; round++) {
        for (size_t i = 0u; i < capacity; i++) {
            held[i] = eos_mempool_alloc(&pool);
            ASSERT_NOT_NULL(held[i]);
            memset(held[i], (int)(0xC0u + i), block_size);
        }
        EXPECT_EQ_INT(EOS_OK, eos_mempool_check(&pool));
        for (size_t i = 0u; i < capacity; i++) {
            EXPECT_EQ_INT(EOS_OK, eos_mempool_free(&pool, held[i]));
        }
        EXPECT_EQ_INT(EOS_OK, eos_mempool_check(&pool));
    }
    for (size_t i = 0u; i < (size_t)GUARD; i++) {
        ASSERT_EQ_UINT(0x5Au, g_storage[i]);
        ASSERT_EQ_UINT(0x5Au, buffer[(size_t)BYTES + i]);
    }
}

/* ---- alloc / free: normal operation ----------------------------------------------------- */

TEST(alloc_hands_out_every_block_once_then_fails)
{
    enum { COUNT = 10 };
    eos_mempool_t pool;
    void *blocks[COUNT];
    size_t block_size;

    ASSERT_EQ_INT(EOS_OK, eos_mempool_init(&pool, g_storage, EOS_MEMPOOL_BUFFER_SIZE(24u, COUNT), 24u));
    block_size = eos_mempool_block_size(&pool);
    ASSERT_EQ_UINT((size_t)COUNT, eos_mempool_capacity(&pool));

    for (size_t i = 0u; i < (size_t)COUNT; i++) {
        blocks[i] = eos_mempool_alloc(&pool);
        ASSERT_NOT_NULL(blocks[i]);
        EXPECT_TRUE(is_aligned(blocks[i]));
        EXPECT_TRUE(eos_mempool_owns(&pool, blocks[i]));
        /* A fresh pool allocates in ascending address order, starting at the buffer. */
        EXPECT_EQ_PTR(g_storage + (i * block_size), blocks[i]);
        EXPECT_EQ_UINT(i + 1u, stats_of(&pool).in_use);
    }

    EXPECT_NULL(eos_mempool_alloc(&pool));
    EXPECT_NULL(eos_mempool_alloc(&pool));
    eos_mempool_stats_t s = stats_of(&pool);
    EXPECT_EQ_UINT((size_t)COUNT, s.capacity);
    EXPECT_EQ_UINT((size_t)COUNT, s.in_use);
    EXPECT_EQ_UINT((size_t)COUNT, s.high_water);
    EXPECT_EQ_UINT(2u, s.alloc_failures);
    EXPECT_EQ_UINT(0u, s.free_errors);
    EXPECT_EQ_UINT(0u, s.corruptions);

    for (size_t i = 0u; i < (size_t)COUNT; i++) {
        EXPECT_EQ_INT(EOS_OK, eos_mempool_free(&pool, blocks[i]));
    }
    EXPECT_EQ_UINT(0u, stats_of(&pool).in_use);
    EXPECT_EQ_INT(EOS_OK, eos_mempool_check(&pool));
}

TEST(most_recently_freed_block_is_reused_first)
{
    eos_mempool_t pool;
    ASSERT_EQ_INT(EOS_OK, eos_mempool_init(&pool, g_storage, 512u, 16u));

    void *a = eos_mempool_alloc(&pool);
    void *b = eos_mempool_alloc(&pool);
    void *c = eos_mempool_alloc(&pool);
    ASSERT_NOT_NULL(c);

    EXPECT_EQ_INT(EOS_OK, eos_mempool_free(&pool, a));
    EXPECT_EQ_INT(EOS_OK, eos_mempool_free(&pool, c));
    EXPECT_EQ_PTR(c, eos_mempool_alloc(&pool)); /* LIFO: the free list is a stack */
    EXPECT_EQ_PTR(a, eos_mempool_alloc(&pool));
    EXPECT_EQ_INT(EOS_OK, eos_mempool_free(&pool, b));
    EXPECT_EQ_PTR(b, eos_mempool_alloc(&pool));
}

TEST(pool_with_a_single_block)
{
    eos_mempool_t pool;
    ASSERT_EQ_INT(EOS_OK, eos_mempool_init(&pool, g_storage, EOS_MEMPOOL_BUFFER_SIZE(40u, 1u), 40u));
    ASSERT_EQ_UINT(1u, eos_mempool_capacity(&pool));

    for (int round = 0; round < 3; round++) {
        void *only = eos_mempool_alloc(&pool);
        EXPECT_EQ_PTR(g_storage, only);
        EXPECT_NULL(eos_mempool_alloc(&pool));
        EXPECT_EQ_INT(EOS_OK, eos_mempool_free(&pool, only));
    }
    EXPECT_EQ_UINT(3u, stats_of(&pool).alloc_failures);
    EXPECT_EQ_UINT(1u, stats_of(&pool).high_water);
    EXPECT_EQ_INT(EOS_OK, eos_mempool_check(&pool));
}

TEST(blocks_keep_their_contents_while_allocated)
{
    enum { COUNT = 9 };
    eos_mempool_t pool;
    unsigned char *blocks[COUNT];
    size_t block_size;

    ASSERT_EQ_INT(EOS_OK, eos_mempool_init(&pool, g_storage, EOS_MEMPOOL_BUFFER_SIZE(33u, COUNT), 33u));
    block_size = eos_mempool_block_size(&pool);
    for (size_t i = 0u; i < (size_t)COUNT; i++) {
        blocks[i] = eos_mempool_alloc(&pool);
        ASSERT_NOT_NULL(blocks[i]);
        memset(blocks[i], (int)(i + 1u), block_size);
    }
    /* Free and re-allocate every other block: the neighbours must not notice. */
    for (size_t i = 0u; i < (size_t)COUNT; i += 2u) {
        EXPECT_EQ_INT(EOS_OK, eos_mempool_free(&pool, blocks[i]));
    }
    for (size_t i = 0u; i < (size_t)COUNT; i += 2u) {
        ASSERT_NOT_NULL(eos_mempool_alloc(&pool));
    }
    for (size_t i = 1u; i < (size_t)COUNT; i += 2u) {
        for (size_t k = 0u; k < block_size; k++) {
            ASSERT_EQ_UINT(i + 1u, blocks[i][k]);
        }
    }
}

/* ---- statistics ------------------------------------------------------------------------- */

TEST(high_water_mark_tracks_the_peak_and_can_be_reset)
{
    eos_mempool_t pool;
    void *p[5];

    ASSERT_EQ_INT(EOS_OK, eos_mempool_init(&pool, g_storage, EOS_MEMPOOL_BUFFER_SIZE(16u, 5u), 16u));
    EXPECT_EQ_UINT(0u, stats_of(&pool).high_water);

    for (size_t i = 0u; i < 4u; i++) {
        p[i] = eos_mempool_alloc(&pool);
    }
    EXPECT_EQ_INT(EOS_OK, eos_mempool_free(&pool, p[3]));
    EXPECT_EQ_INT(EOS_OK, eos_mempool_free(&pool, p[2]));
    EXPECT_EQ_UINT(2u, stats_of(&pool).in_use);
    EXPECT_EQ_UINT(4u, stats_of(&pool).high_water); /* the peak, not the current level */

    EXPECT_EQ_INT(EOS_OK, eos_mempool_reset_stats(&pool));
    eos_mempool_stats_t s = stats_of(&pool);
    EXPECT_EQ_UINT(5u, s.capacity);
    EXPECT_EQ_UINT(2u, s.in_use);
    EXPECT_EQ_UINT(2u, s.high_water); /* a new measurement period starts at the current level */

    p[2] = eos_mempool_alloc(&pool);
    EXPECT_EQ_UINT(3u, stats_of(&pool).high_water);
}

TEST(reset_stats_clears_the_error_counters_only)
{
    eos_mempool_t pool;
    ASSERT_EQ_INT(EOS_OK, eos_mempool_init(&pool, g_storage, EOS_MEMPOOL_BUFFER_SIZE(16u, 1u), 16u));

    ASSERT_NOT_NULL(eos_mempool_alloc(&pool));
    EXPECT_NULL(eos_mempool_alloc(&pool));                     /* one failed allocation */
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_mempool_free(&pool, NULL)); /* one rejected free */
    pool.stats.corruptions = 3u; /* only poison builds can produce these; preset the counter */

    eos_mempool_stats_t s = stats_of(&pool);
    EXPECT_EQ_UINT(1u, s.alloc_failures);
    EXPECT_EQ_UINT(1u, s.free_errors);
    EXPECT_EQ_UINT(3u, s.corruptions);

    EXPECT_EQ_INT(EOS_OK, eos_mempool_reset_stats(&pool));
    s = stats_of(&pool);
    EXPECT_EQ_UINT(0u, s.alloc_failures);
    EXPECT_EQ_UINT(0u, s.free_errors);
    EXPECT_EQ_UINT(0u, s.corruptions);
    EXPECT_EQ_UINT(1u, s.capacity);
    EXPECT_EQ_UINT(1u, s.in_use);
    EXPECT_EQ_UINT(1u, s.high_water);
}

TEST(error_counters_saturate_instead_of_wrapping)
{
    eos_mempool_t pool;
    ASSERT_EQ_INT(EOS_OK, eos_mempool_init(&pool, g_storage, EOS_MEMPOOL_BUFFER_SIZE(16u, 1u), 16u));
    ASSERT_NOT_NULL(eos_mempool_alloc(&pool));

    /* Reaching 2^32 - 1 honestly would take hours; preset the private counters instead. */
    pool.stats.alloc_failures = UINT32_MAX - 1u;
    pool.stats.free_errors = UINT32_MAX - 1u;
    for (int i = 0; i < 3; i++) {
        EXPECT_NULL(eos_mempool_alloc(&pool));
        EXPECT_EQ_INT(EOS_ERR_ARG, eos_mempool_free(&pool, NULL));
    }
    EXPECT_EQ_UINT(UINT32_MAX, stats_of(&pool).alloc_failures);
    EXPECT_EQ_UINT(UINT32_MAX, stats_of(&pool).free_errors);
}

/* ---- free: validation ------------------------------------------------------------------- */

TEST(free_rejects_null_foreign_and_interior_pointers)
{
    eos_mempool_t pool;
    eos_mempool_t other;
    int on_stack = 0;
    size_t half = STORAGE_SIZE / 2u;

    ASSERT_EQ_INT(EOS_OK, eos_mempool_init(&pool, g_storage, 400u, 24u));
    ASSERT_EQ_INT(EOS_OK, eos_mempool_init(&other, g_storage + half, 400u, 24u));
    size_t block_size = eos_mempool_block_size(&pool);
    size_t capacity = eos_mempool_capacity(&pool);
    unsigned char *mine = eos_mempool_alloc(&pool);
    unsigned char *theirs = eos_mempool_alloc(&other);
    ASSERT_NOT_NULL(mine);
    ASSERT_NOT_NULL(theirs);

    EXPECT_EQ_INT(EOS_ERR_ARG, eos_mempool_free(NULL, mine));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_mempool_free(&pool, NULL));

    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_mempool_free(&pool, &on_stack));
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_mempool_free(&pool, theirs));
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_mempool_free(&other, mine));
    /* First address past the last block: inside the caller's buffer, but not a block. */
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_mempool_free(&pool, g_storage + (capacity * block_size)));

    EXPECT_EQ_INT(EOS_ERR_NOT_FOUND, eos_mempool_free(&pool, mine + 1u));
    EXPECT_EQ_INT(EOS_ERR_NOT_FOUND, eos_mempool_free(&pool, mine + (block_size - 1u)));
    EXPECT_EQ_INT(EOS_ERR_NOT_FOUND, eos_mempool_free(&pool, mine + block_size + ALIGN / 2u));

    /* Every rejection was counted (the NULL-pool call cannot be), and nothing else changed. */
    eos_mempool_stats_t s = stats_of(&pool);
    EXPECT_EQ_UINT(7u, s.free_errors);
    EXPECT_EQ_UINT(1u, s.in_use);
    EXPECT_EQ_UINT(1u, stats_of(&other).free_errors);
    EXPECT_EQ_INT(EOS_OK, eos_mempool_check(&pool));
    EXPECT_EQ_INT(EOS_OK, eos_mempool_free(&pool, mine));
    EXPECT_EQ_INT(EOS_OK, eos_mempool_free(&other, theirs));
}

TEST(owns_recognizes_block_start_addresses_only)
{
    eos_mempool_t pool;
    int on_stack = 0;

    ASSERT_EQ_INT(EOS_OK, eos_mempool_init(&pool, g_storage, 400u, 24u));
    size_t block_size = eos_mempool_block_size(&pool);
    size_t capacity = eos_mempool_capacity(&pool);

    EXPECT_TRUE(eos_mempool_owns(&pool, g_storage));                                  /* free block */
    EXPECT_TRUE(eos_mempool_owns(&pool, g_storage + ((capacity - 1u) * block_size))); /* last */
    EXPECT_FALSE(eos_mempool_owns(&pool, g_storage + (capacity * block_size)));
    EXPECT_FALSE(eos_mempool_owns(&pool, g_storage + 1u));
    EXPECT_FALSE(eos_mempool_owns(&pool, &on_stack));
    EXPECT_FALSE(eos_mempool_owns(&pool, NULL));
    EXPECT_FALSE(eos_mempool_owns(NULL, g_storage));
}

TEST(free_with_nothing_allocated_is_a_state_error)
{
    eos_mempool_t pool;
    ASSERT_EQ_INT(EOS_OK, eos_mempool_init(&pool, g_storage, 400u, 24u));

    /* A valid block address that was never handed out: detected in every configuration. */
    EXPECT_EQ_INT(EOS_ERR_STATE, eos_mempool_free(&pool, g_storage));

    void *p = eos_mempool_alloc(&pool);
    EXPECT_EQ_INT(EOS_OK, eos_mempool_free(&pool, p));
    EXPECT_EQ_INT(EOS_ERR_STATE, eos_mempool_free(&pool, p)); /* double free, pool empty */
    EXPECT_EQ_UINT(2u, stats_of(&pool).free_errors);
    EXPECT_EQ_UINT(0u, stats_of(&pool).in_use);
    EXPECT_EQ_INT(EOS_OK, eos_mempool_check(&pool));
}

#if CHECKED

TEST(double_free_is_rejected_while_other_blocks_are_allocated)
{
    eos_mempool_t pool;
    ASSERT_EQ_INT(EOS_OK, eos_mempool_init(&pool, g_storage, 400u, 24u));
    size_t block_size = eos_mempool_block_size(&pool);

    void *a = eos_mempool_alloc(&pool);
    void *b = eos_mempool_alloc(&pool);
    ASSERT_NOT_NULL(b);

    EXPECT_EQ_INT(EOS_OK, eos_mempool_free(&pool, a));
    EXPECT_EQ_INT(EOS_ERR_STATE, eos_mempool_free(&pool, a));
    EXPECT_EQ_INT(EOS_ERR_STATE, eos_mempool_free(&pool, a));
    /* A block that was never allocated is rejected the same way. */
    EXPECT_EQ_INT(EOS_ERR_STATE, eos_mempool_free(&pool, g_storage + (3u * block_size)));

    EXPECT_EQ_UINT(3u, stats_of(&pool).free_errors);
    EXPECT_EQ_UINT(1u, stats_of(&pool).in_use);
    EXPECT_EQ_INT(EOS_OK, eos_mempool_check(&pool));

    /* The rejected calls did no damage: the next two allocations are different blocks. */
    void *c = eos_mempool_alloc(&pool);
    void *d = eos_mempool_alloc(&pool);
    EXPECT_EQ_PTR(a, c);
    EXPECT_TRUE((d != c) && (d != b));
    EXPECT_NOT_NULL(d);
}

#else /* !CHECKED */

/*
 * Documents what disabling the check costs: a double free while another block is allocated is
 * accepted, links the block to itself, and from then on the pool hands out the same block
 * forever. eos_mempool_check() still notices afterwards.
 */
TEST(without_the_check_a_double_free_corrupts_the_pool_and_check_reports_it)
{
    eos_mempool_t pool;
    ASSERT_EQ_INT(EOS_OK, eos_mempool_init(&pool, g_storage, 400u, 24u));

    void *a = eos_mempool_alloc(&pool);
    void *b = eos_mempool_alloc(&pool);
    ASSERT_NOT_NULL(b);

    EXPECT_EQ_INT(EOS_OK, eos_mempool_free(&pool, a));
    EXPECT_EQ_INT(EOS_OK, eos_mempool_check(&pool));
    EXPECT_EQ_INT(EOS_OK, eos_mempool_free(&pool, a)); /* the bug goes unnoticed here... */
    EXPECT_EQ_INT(EOS_ERR_INTERNAL, eos_mempool_check(&pool)); /* ...and is visible here */
#if !POISONED
    EXPECT_EQ_PTR(a, eos_mempool_alloc(&pool));
    EXPECT_EQ_PTR(a, eos_mempool_alloc(&pool)); /* two owners of one block */
#endif
}

#endif /* CHECKED */

/* ---- poisoning -------------------------------------------------------------------------- */

#if POISONED

static bool tail_is_poison(const unsigned char *block, size_t block_size)
{
    for (size_t i = LINK_SIZE; i < block_size; i++) {
        if (block[i] != (unsigned char)EOS_MEMPOOL_POISON_BYTE) {
            return false;
        }
    }
    return true;
}

TEST(free_blocks_are_filled_with_the_poison_pattern)
{
    eos_mempool_t pool;
    ASSERT_EQ_INT(EOS_OK, eos_mempool_init(&pool, g_storage, 400u, 40u));
    size_t block_size = eos_mempool_block_size(&pool);

    /* Never-used blocks are poisoned by init, so a fresh allocation shows the pattern. */
    unsigned char *p = eos_mempool_alloc(&pool);
    ASSERT_NOT_NULL(p);
    EXPECT_TRUE(tail_is_poison(p, block_size));

    memset(p, 0x11, block_size);
    EXPECT_EQ_INT(EOS_OK, eos_mempool_free(&pool, p));
    EXPECT_TRUE(tail_is_poison(p, block_size)); /* reading p now is the bug being simulated */
}

TEST(write_after_free_is_detected_at_the_next_allocation)
{
    eos_mempool_t pool;
    ASSERT_EQ_INT(EOS_OK, eos_mempool_init(&pool, g_storage, 400u, 40u));
    size_t block_size = eos_mempool_block_size(&pool);

    unsigned char *stale = eos_mempool_alloc(&pool);
    ASSERT_NOT_NULL(stale);
    EXPECT_EQ_INT(EOS_OK, eos_mempool_free(&pool, stale));

    stale[block_size - 1u] = 0x00; /* the use-after-free */

    EXPECT_NULL(eos_mempool_alloc(&pool));
    EXPECT_NULL(eos_mempool_alloc(&pool)); /* the pool keeps refusing */
    eos_mempool_stats_t s = stats_of(&pool);
    EXPECT_EQ_UINT(2u, s.corruptions);
    EXPECT_EQ_UINT(0u, s.alloc_failures); /* not an "out of blocks" event */
    EXPECT_EQ_UINT(0u, s.in_use);
    EXPECT_EQ_INT(EOS_ERR_INTERNAL, eos_mempool_check(&pool));

    /* Undo the damage to show that nothing else was affected. */
    stale[block_size - 1u] = (unsigned char)EOS_MEMPOOL_POISON_BYTE;
    EXPECT_EQ_INT(EOS_OK, eos_mempool_check(&pool));
    EXPECT_EQ_PTR(stale, eos_mempool_alloc(&pool));
}

TEST(a_damaged_free_list_link_is_never_followed)
{
    eos_mempool_t pool;
    ASSERT_EQ_INT(EOS_OK, eos_mempool_init(&pool, g_storage, 400u, 40u));

    unsigned char *stale = eos_mempool_alloc(&pool);
    unsigned char *live = eos_mempool_alloc(&pool);
    ASSERT_NOT_NULL(live);
    EXPECT_EQ_INT(EOS_OK, eos_mempool_free(&pool, stale));

    /* Write-after-free into the first bytes: this is where the free-list link lives. */
    unsigned char saved[sizeof(void *)];
    memcpy(saved, stale, sizeof saved);

    void *wild = &pool; /* an address outside the pool */
    memcpy(stale, &wild, sizeof wild);
    EXPECT_NULL(eos_mempool_alloc(&pool));

    void *interior = stale + 1; /* inside the pool, not a block start */
    memcpy(stale, &interior, sizeof interior);
    EXPECT_NULL(eos_mempool_alloc(&pool));

    EXPECT_EQ_UINT(2u, stats_of(&pool).corruptions);
    EXPECT_EQ_INT(EOS_ERR_INTERNAL, eos_mempool_check(&pool));

#if CHECKED
    void *allocated = live; /* a real block, but one that is in use */
    memcpy(stale, &allocated, sizeof allocated);
    EXPECT_NULL(eos_mempool_alloc(&pool));
    EXPECT_EQ_UINT(3u, stats_of(&pool).corruptions);
#endif

    memcpy(stale, saved, sizeof saved);
    EXPECT_EQ_INT(EOS_OK, eos_mempool_check(&pool));
    EXPECT_EQ_PTR(stale, eos_mempool_alloc(&pool));
    EXPECT_EQ_INT(EOS_OK, eos_mempool_free(&pool, live));
}

#else /* !POISONED */

/* Without poisoning, free() writes only the link: the rest of a freed block keeps its bytes. */
TEST(without_poison_free_writes_only_the_link)
{
    eos_mempool_t pool;
    ASSERT_EQ_INT(EOS_OK, eos_mempool_init(&pool, g_storage, 400u, 40u));
    size_t block_size = eos_mempool_block_size(&pool);

    unsigned char *p = eos_mempool_alloc(&pool);
    ASSERT_NOT_NULL(p);
    memset(p, 0x77, block_size);
    EXPECT_EQ_INT(EOS_OK, eos_mempool_free(&pool, p));
    for (size_t i = LINK_SIZE; i < block_size; i++) {
        ASSERT_EQ_UINT(0x77u, p[i]);
    }
    EXPECT_EQ_UINT(0u, stats_of(&pool).corruptions);
}

#endif /* POISONED */

/* ---- lock callbacks --------------------------------------------------------------------- */

struct lock_probe {
    unsigned locks;
    unsigned unlocks;
    unsigned depth;      /* currently held: must never exceed 1 */
    unsigned max_depth;
    uintptr_t last_key;
    bool key_mismatch;
};

static uintptr_t probe_lock(void *ctx)
{
    struct lock_probe *probe = ctx;
    probe->locks++;
    probe->depth++;
    if (probe->depth > probe->max_depth) {
        probe->max_depth = probe->depth;
    }
    probe->last_key = 0xC0DE0000u + probe->locks; /* a different key each time */
    return probe->last_key;
}

static void probe_unlock(void *ctx, uintptr_t key)
{
    struct lock_probe *probe = ctx;
    probe->unlocks++;
    probe->depth--;
    if (key != probe->last_key) {
        probe->key_mismatch = true;
    }
}

TEST(set_lock_validates_its_arguments)
{
    eos_mempool_t pool;
    struct lock_probe probe = {0};
    ASSERT_EQ_INT(EOS_OK, eos_mempool_init(&pool, g_storage, 400u, 24u));

    EXPECT_EQ_INT(EOS_ERR_ARG, eos_mempool_set_lock(NULL, probe_lock, probe_unlock, &probe));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_mempool_set_lock(&pool, probe_lock, NULL, &probe));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_mempool_set_lock(&pool, NULL, probe_unlock, &probe));
    EXPECT_EQ_INT(EOS_OK, eos_mempool_set_lock(&pool, probe_lock, probe_unlock, NULL));
    EXPECT_EQ_INT(EOS_OK, eos_mempool_set_lock(&pool, NULL, NULL, NULL));
}

TEST(every_state_changing_call_runs_inside_exactly_one_lock)
{
    eos_mempool_t pool;
    struct lock_probe probe = {0};
    eos_mempool_stats_t s;

    ASSERT_EQ_INT(EOS_OK, eos_mempool_init(&pool, g_storage, EOS_MEMPOOL_BUFFER_SIZE(24u, 1u), 24u));
    ASSERT_EQ_INT(EOS_OK, eos_mempool_set_lock(&pool, probe_lock, probe_unlock, &probe));

    void *p = eos_mempool_alloc(&pool);
    EXPECT_EQ_UINT(1u, probe.locks);
    EXPECT_NULL(eos_mempool_alloc(&pool)); /* failure paths must unlock too */
    EXPECT_EQ_UINT(2u, probe.locks);
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_mempool_free(&pool, NULL));
    EXPECT_EQ_UINT(3u, probe.locks);
    EXPECT_EQ_INT(EOS_OK, eos_mempool_free(&pool, p));
    EXPECT_EQ_UINT(4u, probe.locks);
    EXPECT_EQ_INT(EOS_OK, eos_mempool_get_stats(&pool, &s));
    EXPECT_EQ_UINT(5u, probe.locks);
    EXPECT_EQ_INT(EOS_OK, eos_mempool_reset_stats(&pool));
    EXPECT_EQ_UINT(6u, probe.locks);
    EXPECT_EQ_INT(EOS_OK, eos_mempool_check(&pool));
    EXPECT_EQ_UINT(7u, probe.locks);

    /* Queries of immutable fields do not need the lock. */
    (void)eos_mempool_capacity(&pool);
    (void)eos_mempool_block_size(&pool);
    (void)eos_mempool_owns(&pool, p);
    EXPECT_EQ_UINT(7u, probe.locks);

    EXPECT_EQ_UINT(probe.locks, probe.unlocks);
    EXPECT_EQ_UINT(0u, probe.depth);
    EXPECT_EQ_UINT(1u, probe.max_depth); /* never taken recursively */
    EXPECT_FALSE(probe.key_mismatch);    /* unlock always got the value lock returned */

    /* Removing the lock, and re-initializing, both stop the callbacks. */
    EXPECT_EQ_INT(EOS_OK, eos_mempool_set_lock(&pool, NULL, NULL, NULL));
    EXPECT_NOT_NULL(eos_mempool_alloc(&pool));
    EXPECT_EQ_UINT(7u, probe.locks);
    ASSERT_EQ_INT(EOS_OK, eos_mempool_set_lock(&pool, probe_lock, probe_unlock, &probe));
    ASSERT_EQ_INT(EOS_OK, eos_mempool_init(&pool, g_storage, 400u, 24u));
    EXPECT_NOT_NULL(eos_mempool_alloc(&pool));
    EXPECT_EQ_UINT(7u, probe.locks);
}

/* ---- NULL and uninitialized objects ----------------------------------------------------- */

TEST(null_pool_is_handled_by_every_function)
{
    eos_mempool_t pool;
    eos_mempool_stats_t s;
    ASSERT_EQ_INT(EOS_OK, eos_mempool_init(&pool, g_storage, 400u, 24u));

    EXPECT_NULL(eos_mempool_alloc(NULL));
    EXPECT_EQ_UINT(0u, eos_mempool_block_size(NULL));
    EXPECT_EQ_UINT(0u, eos_mempool_capacity(NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_mempool_get_stats(NULL, &s));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_mempool_get_stats(&pool, NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_mempool_reset_stats(NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_mempool_check(NULL));
}

TEST(zero_initialized_pool_behaves_as_an_empty_pool)
{
    static eos_mempool_t pool; /* static storage: all members zero / NULL, init never called */

    EXPECT_NULL(eos_mempool_alloc(&pool));
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_mempool_free(&pool, g_storage));
    EXPECT_FALSE(eos_mempool_owns(&pool, g_storage));
    EXPECT_EQ_UINT(0u, eos_mempool_capacity(&pool));
    EXPECT_EQ_INT(EOS_OK, eos_mempool_check(&pool));
}

/* ---- consistency check ------------------------------------------------------------------ */

TEST(check_detects_counter_and_list_damage)
{
    eos_mempool_t pool;
    ASSERT_EQ_INT(EOS_OK, eos_mempool_init(&pool, g_storage, EOS_MEMPOOL_BUFFER_SIZE(24u, 4u), 24u));
    void *a = eos_mempool_alloc(&pool);
    ASSERT_NOT_NULL(a);
    EXPECT_EQ_INT(EOS_OK, eos_mempool_check(&pool));

    /* Simulate memory corruption of the pool object itself, one field at a time. */
    pool.stats.in_use = 2u; /* free list is now one node too long for the counter */
    EXPECT_EQ_INT(EOS_ERR_INTERNAL, eos_mempool_check(&pool));
    pool.stats.in_use = 0u; /* ...and now one node too short */
    EXPECT_EQ_INT(EOS_ERR_INTERNAL, eos_mempool_check(&pool));
    pool.stats.in_use = 5u; /* more blocks in use than exist */
    EXPECT_EQ_INT(EOS_ERR_INTERNAL, eos_mempool_check(&pool));
    pool.stats.in_use = 1u;
    EXPECT_EQ_INT(EOS_OK, eos_mempool_check(&pool));

    unsigned char *head = pool.free_head;
    pool.free_head = head + 1; /* not a block boundary */
    EXPECT_EQ_INT(EOS_ERR_INTERNAL, eos_mempool_check(&pool));
    pool.free_head = (unsigned char *)&pool; /* outside the pool */
    EXPECT_EQ_INT(EOS_ERR_INTERNAL, eos_mempool_check(&pool));
    pool.free_head = head;
    EXPECT_EQ_INT(EOS_OK, eos_mempool_check(&pool));

#if CHECKED
    unsigned char bits = pool.bitmap[0]; /* 0x01: block 0 allocated, blocks 1..3 free */
    EXPECT_EQ_UINT(0x01u, bits);
    pool.bitmap[0] = 0x09u; /* block 3 marked allocated while it sits on the free list */
    EXPECT_EQ_INT(EOS_ERR_INTERNAL, eos_mempool_check(&pool));
    pool.bitmap[0] = 0x08u; /* right number of allocated bits, wrong block */
    EXPECT_EQ_INT(EOS_ERR_INTERNAL, eos_mempool_check(&pool));
    pool.bitmap[0] = 0x00u; /* an allocated block marked free */
    EXPECT_EQ_INT(EOS_ERR_INTERNAL, eos_mempool_check(&pool));
    pool.bitmap[0] = bits;
    EXPECT_EQ_INT(EOS_OK, eos_mempool_check(&pool));
#endif
    EXPECT_EQ_INT(EOS_OK, eos_mempool_free(&pool, a));
}

/* ---- randomized test against a model ---------------------------------------------------- */

/*
 * Model: an array of the pointers we currently hold plus the byte each block was filled with.
 * After every operation the pool's counters must match the model, and before every free the
 * block must still contain its own fill byte (so no two live blocks overlap and the pool never
 * writes into an allocated block).
 */
TEST(randomized_operations_match_a_simple_model)
{
    enum { CAPACITY = 37, STEPS = 20000 };
    eos_mempool_t pool;
    unsigned char *held[CAPACITY];
    unsigned char fill[CAPACITY];
    size_t held_count = 0u;
    size_t model_peak = 0u;
    uint32_t model_failures = 0u;
    uint32_t model_free_errors = 0u;

    g_rng_state = 0x1234ABCDu; /* fixed seed: the same sequence on every run and host */
    ASSERT_EQ_INT(EOS_OK, eos_mempool_init(&pool, g_storage, EOS_MEMPOOL_BUFFER_SIZE(28u, CAPACITY), 28u));
    ASSERT_EQ_UINT((size_t)CAPACITY, eos_mempool_capacity(&pool));
    size_t block_size = eos_mempool_block_size(&pool);

    for (int step = 0; step < STEPS; step++) {
        uint32_t r = rng_next();
        uint32_t choice = r % 100u;

        if (choice < 55u) { /* allocate */
            unsigned char *p = eos_mempool_alloc(&pool);
            if (held_count == (size_t)CAPACITY) {
                ASSERT_TRUE(p == NULL);
                model_failures++;
            } else {
                ASSERT_NOT_NULL(p);
                ASSERT_TRUE(eos_mempool_owns(&pool, p));
                for (size_t i = 0u; i < held_count; i++) {
                    ASSERT_TRUE(held[i] != p); /* never the same block twice */
                }
#if POISONED
                ASSERT_TRUE(tail_is_poison(p, block_size));
#endif
                fill[held_count] = (unsigned char)(r >> 8);
                memset(p, fill[held_count], block_size);
                held[held_count++] = p;
                if (held_count > model_peak) {
                    model_peak = held_count;
                }
            }
        } else if ((choice < 95u) && (held_count > 0u)) { /* free a random held block */
            size_t victim = (size_t)(r >> 8) % held_count;
            unsigned char *p = held[victim];
            for (size_t k = 0u; k < block_size; k++) {
                ASSERT_EQ_UINT(fill[victim], p[k]);
            }
            ASSERT_EQ_INT(EOS_OK, eos_mempool_free(&pool, p));
            held[victim] = held[held_count - 1u];
            fill[victim] = fill[held_count - 1u];
            held_count--;
#if CHECKED
            if ((r & 0x10000u) != 0u) { /* sometimes free it again: must bounce off */
                ASSERT_EQ_INT(EOS_ERR_STATE, eos_mempool_free(&pool, p));
                model_free_errors++;
            }
#endif
        } else if (held_count > 0u) { /* invalid free of an interior pointer */
            size_t victim = (size_t)(r >> 8) % held_count;
            ASSERT_EQ_INT(EOS_ERR_NOT_FOUND, eos_mempool_free(&pool, held[victim] + 1u));
            model_free_errors++;
        }

        eos_mempool_stats_t s = stats_of(&pool);
        ASSERT_EQ_UINT(held_count, s.in_use);
        ASSERT_EQ_UINT(model_peak, s.high_water);
        ASSERT_EQ_UINT(model_failures, s.alloc_failures);
        ASSERT_EQ_UINT(model_free_errors, s.free_errors);
        if ((step % 64) == 0) {
            ASSERT_EQ_INT(EOS_OK, eos_mempool_check(&pool));
        }
    }

    /* The run must have exercised the interesting states, or the test proves little. */
    EXPECT_EQ_UINT((size_t)CAPACITY, model_peak);
    EXPECT_TRUE(model_failures > 0u);
    EXPECT_TRUE(model_free_errors > 0u);

    while (held_count > 0u) {
        held_count--;
        ASSERT_EQ_INT(EOS_OK, eos_mempool_free(&pool, held[held_count]));
    }
    EXPECT_EQ_UINT(0u, stats_of(&pool).in_use);
    EXPECT_EQ_UINT(0u, stats_of(&pool).corruptions);
    EXPECT_EQ_INT(EOS_OK, eos_mempool_check(&pool));
}

int main(void)
{
    RUN_TEST(features_report_the_build_configuration);
    RUN_TEST(init_rejects_null_and_zero_arguments);
    RUN_TEST(init_rejects_block_sizes_that_would_overflow);
    RUN_TEST(init_rejects_a_buffer_too_small_for_one_block);
    RUN_TEST(failed_init_leaves_the_pool_object_untouched);
    RUN_TEST(block_size_is_rounded_to_pointer_size_and_max_alignment);
    RUN_TEST(sizing_macro_yields_exactly_the_requested_count);
    RUN_TEST(capacity_is_the_maximum_that_fits_for_every_buffer_size);
    RUN_TEST(unaligned_buffer_is_padded_and_blocks_stay_inside_it);
    RUN_TEST(pool_and_full_blocks_do_not_write_outside_their_memory);
    RUN_TEST(alloc_hands_out_every_block_once_then_fails);
    RUN_TEST(most_recently_freed_block_is_reused_first);
    RUN_TEST(pool_with_a_single_block);
    RUN_TEST(blocks_keep_their_contents_while_allocated);
    RUN_TEST(high_water_mark_tracks_the_peak_and_can_be_reset);
    RUN_TEST(reset_stats_clears_the_error_counters_only);
    RUN_TEST(error_counters_saturate_instead_of_wrapping);
    RUN_TEST(free_rejects_null_foreign_and_interior_pointers);
    RUN_TEST(owns_recognizes_block_start_addresses_only);
    RUN_TEST(free_with_nothing_allocated_is_a_state_error);
#if CHECKED
    RUN_TEST(double_free_is_rejected_while_other_blocks_are_allocated);
#else
    RUN_TEST(without_the_check_a_double_free_corrupts_the_pool_and_check_reports_it);
#endif
#if POISONED
    RUN_TEST(free_blocks_are_filled_with_the_poison_pattern);
    RUN_TEST(write_after_free_is_detected_at_the_next_allocation);
    RUN_TEST(a_damaged_free_list_link_is_never_followed);
#else
    RUN_TEST(without_poison_free_writes_only_the_link);
#endif
    RUN_TEST(set_lock_validates_its_arguments);
    RUN_TEST(every_state_changing_call_runs_inside_exactly_one_lock);
    RUN_TEST(null_pool_is_handled_by_every_function);
    RUN_TEST(zero_initialized_pool_behaves_as_an_empty_pool);
    RUN_TEST(check_detects_counter_and_list_damage);
    RUN_TEST(randomized_operations_match_a_simple_model);
    return UTEST_REPORT();
}

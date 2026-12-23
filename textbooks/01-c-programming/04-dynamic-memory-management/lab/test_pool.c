/**
 * @file test_pool.c
 * @brief Acceptance tests for the fixed-block pool lab. You should not need to edit this.
 *
 * Read a failing test as a statement of the requirement it checks: the R-numbers refer to
 * the requirements in ../lab.md.
 */
#include "pool.h"
#include "utest.h"

#define GUARD      32u   /* untouchable bytes on each side of the pool's buffer */
#define BUF_BYTES  512u
#define GUARD_BYTE 0xCDu

/* The pool gets the middle BUF_BYTES of this array; the guards detect out-of-bounds
 * writes even when no sanitizer is in use. max_align_t makes the array well aligned. */
static max_align_t arena_storage[(GUARD + BUF_BYTES + GUARD) / sizeof(max_align_t) + 1u];
static unsigned char *const arena = (unsigned char *)arena_storage;
static pool_t pool;

static unsigned char *buf(void)
{
    return arena + GUARD; /* GUARD is a multiple of every realistic POOL_ALIGN */
}

static void reset_arena(void)
{
    memset(arena, (int)GUARD_BYTE, sizeof arena_storage);
    memset(&pool, 0, sizeof pool);
}

static int guards_intact(void)
{
    for (size_t i = 0; i < GUARD; i++) {
        if (arena[i] != GUARD_BYTE || arena[GUARD + BUF_BYTES + i] != GUARD_BYTE) {
            return 0;
        }
    }
    return 1;
}

static size_t round_up(size_t n, size_t multiple)
{
    return (n + multiple - 1u) / multiple * multiple;
}

/* Index of a block pointer, or SIZE_MAX if it is not a block start inside the buffer. */
static size_t index_of(const void *block, size_t block_size)
{
    uintptr_t p = (uintptr_t)block;
    uintptr_t lo = (uintptr_t)buf();
    if (p < lo || p >= lo + BUF_BYTES || (p - lo) % block_size != 0u) {
        return SIZE_MAX;
    }
    return (size_t)((p - lo) / block_size);
}

/* ---- R1: pool_init ------------------------------------------------------------------ */

TEST(r1_init_reports_capacity_and_block_size)
{
    reset_arena();
    size_t bs = round_up(24u, POOL_ALIGN);
    ASSERT_EQ_INT(POOL_OK, pool_init(&pool, buf(), BUF_BYTES, 24u));
    EXPECT_EQ_UINT(bs, pool_block_size(&pool));
    EXPECT_EQ_UINT(BUF_BYTES / bs, pool_capacity(&pool));
    EXPECT_EQ_UINT(BUF_BYTES / bs, pool_free_count(&pool));
    EXPECT_EQ_UINT(BUF_BYTES / bs, pool_min_free(&pool));
}

TEST(r1_block_size_is_rounded_up_to_alignment_and_pointer_size)
{
    reset_arena();
    ASSERT_EQ_INT(POOL_OK, pool_init(&pool, buf(), BUF_BYTES, 1u));
    size_t bs = pool_block_size(&pool);
    EXPECT_TRUE(bs >= sizeof(void *));          /* a free block must hold a link */
    EXPECT_EQ_UINT(0, bs % POOL_ALIGN);
    EXPECT_EQ_UINT(round_up(sizeof(void *), POOL_ALIGN), bs);
    EXPECT_EQ_UINT(BUF_BYTES / bs, pool_capacity(&pool));

    reset_arena();
    ASSERT_EQ_INT(POOL_OK, pool_init(&pool, buf(), BUF_BYTES, POOL_ALIGN + 1u));
    EXPECT_EQ_UINT(2u * POOL_ALIGN, pool_block_size(&pool));
}

TEST(r1_init_rejects_unusable_arguments)
{
    reset_arena();
    EXPECT_EQ_INT(POOL_ERR_ARG, pool_init(NULL, buf(), BUF_BYTES, 16u));
    EXPECT_EQ_INT(POOL_ERR_ARG, pool_init(&pool, NULL, BUF_BYTES, 16u));
    EXPECT_EQ_INT(POOL_ERR_ARG, pool_init(&pool, buf(), BUF_BYTES, 0u));
    EXPECT_EQ_INT(POOL_ERR_ARG, pool_init(&pool, buf(), 0u, 16u));
    /* Too small for even one block. */
    EXPECT_EQ_INT(POOL_ERR_ARG, pool_init(&pool, buf(), POOL_ALIGN - 1u, POOL_ALIGN));
    EXPECT_EQ_INT(POOL_ERR_ARG, pool_init(&pool, buf(), BUF_BYTES, BUF_BYTES + 1u));
    /* A block size so large that rounding it up would overflow size_t. */
    EXPECT_EQ_INT(POOL_ERR_ARG, pool_init(&pool, buf(), BUF_BYTES, SIZE_MAX));
    EXPECT_TRUE(guards_intact());
}

TEST(r1_exact_fit_buffer_gives_one_block)
{
    reset_arena();
    ASSERT_EQ_INT(POOL_OK, pool_init(&pool, buf(), 4u * POOL_ALIGN, 4u * POOL_ALIGN));
    EXPECT_EQ_UINT(1, pool_capacity(&pool));
    void *only = pool_alloc(&pool);
    EXPECT_EQ_PTR(buf(), only);
    EXPECT_NULL(pool_alloc(&pool));
}

TEST(r1_unaligned_buffer_is_aligned_and_capacity_shrinks)
{
    reset_arena();
    size_t bs = 2u * POOL_ALIGN;
    /* Start one byte late: the pool must skip POOL_ALIGN - 1 bytes to the next boundary. */
    ASSERT_EQ_INT(POOL_OK, pool_init(&pool, buf() + 1, BUF_BYTES - 1u, bs));
    EXPECT_EQ_UINT((BUF_BYTES - POOL_ALIGN) / bs, pool_capacity(&pool));
    void *first = pool_alloc(&pool);
    ASSERT_NOT_NULL(first);
    EXPECT_EQ_PTR(buf() + POOL_ALIGN, first);
    EXPECT_EQ_UINT(0, (uintptr_t)first % POOL_ALIGN);
    EXPECT_TRUE(guards_intact());
}

/* ---- R2, R3: pool_alloc ------------------------------------------------------------- */

TEST(r2_fresh_pool_hands_out_blocks_in_address_order)
{
    reset_arena();
    ASSERT_EQ_INT(POOL_OK, pool_init(&pool, buf(), BUF_BYTES, 32u));
    size_t bs = pool_block_size(&pool);
    size_t cap = pool_capacity(&pool);
    ASSERT_TRUE(cap >= 4u);
    for (size_t i = 0; i < cap; i++) {
        unsigned char *p = pool_alloc(&pool);
        ASSERT_NOT_NULL(p);
        EXPECT_EQ_PTR(buf() + i * bs, p);
        EXPECT_EQ_UINT(cap - i - 1u, pool_free_count(&pool));
    }
}

TEST(r2_exhausted_pool_returns_null_and_stays_usable)
{
    reset_arena();
    ASSERT_EQ_INT(POOL_OK, pool_init(&pool, buf(), BUF_BYTES, 64u));
    size_t cap = pool_capacity(&pool);
    void *last = NULL;
    for (size_t i = 0; i < cap; i++) {
        last = pool_alloc(&pool);
        ASSERT_NOT_NULL(last);
    }
    EXPECT_NULL(pool_alloc(&pool));
    EXPECT_NULL(pool_alloc(&pool)); /* asking again must not break anything */
    EXPECT_EQ_UINT(0, pool_free_count(&pool));
    EXPECT_EQ_INT(POOL_OK, pool_free(&pool, last));
    EXPECT_EQ_PTR(last, pool_alloc(&pool));
    EXPECT_NULL(pool_alloc(NULL));
}

TEST(r3_blocks_are_fully_writable_and_do_not_overlap)
{
    reset_arena();
    ASSERT_EQ_INT(POOL_OK, pool_init(&pool, buf(), BUF_BYTES, 40u));
    size_t bs = pool_block_size(&pool);
    size_t cap = pool_capacity(&pool);
    unsigned char *blocks[BUF_BYTES / sizeof(void *)];
    ASSERT_TRUE(cap > 0u && cap <= sizeof blocks / sizeof blocks[0]);
    for (size_t i = 0; i < cap; i++) {
        blocks[i] = pool_alloc(&pool);
        ASSERT_NOT_NULL(blocks[i]);
        memset(blocks[i], (int)(i + 1u), bs); /* every byte of the block is the caller's */
    }
    for (size_t i = 0; i < cap; i++) {
        for (size_t k = 0; k < bs; k++) {
            ASSERT_EQ_UINT(i + 1u, blocks[i][k]);
        }
    }
    EXPECT_TRUE(guards_intact());
    /* The pool must not have kept bookkeeping inside allocated blocks: after the caller
     * scribbled over all of them, freeing and re-allocating must still work. */
    for (size_t i = 0; i < cap; i++) {
        ASSERT_EQ_INT(POOL_OK, pool_free(&pool, blocks[i]));
    }
    EXPECT_EQ_UINT(cap, pool_free_count(&pool));
    for (size_t i = 0; i < cap; i++) {
        ASSERT_NOT_NULL(pool_alloc(&pool));
    }
    EXPECT_NULL(pool_alloc(&pool));
    EXPECT_TRUE(guards_intact());
}

/* ---- R4: pool_free ------------------------------------------------------------------ */

TEST(r4_most_recently_freed_block_is_reused_first)
{
    reset_arena();
    ASSERT_EQ_INT(POOL_OK, pool_init(&pool, buf(), BUF_BYTES, 32u));
    void *a = pool_alloc(&pool);
    void *b = pool_alloc(&pool);
    void *c = pool_alloc(&pool);
    ASSERT_NOT_NULL(c);
    ASSERT_EQ_INT(POOL_OK, pool_free(&pool, a));
    ASSERT_EQ_INT(POOL_OK, pool_free(&pool, c));
    ASSERT_EQ_INT(POOL_OK, pool_free(&pool, b));
    EXPECT_EQ_PTR(b, pool_alloc(&pool)); /* LIFO: last freed, first reused */
    EXPECT_EQ_PTR(c, pool_alloc(&pool));
    EXPECT_EQ_PTR(a, pool_alloc(&pool));
}

TEST(r4_free_rejects_null_and_foreign_pointers)
{
    reset_arena();
    ASSERT_EQ_INT(POOL_OK, pool_init(&pool, buf(), BUF_BYTES, 32u));
    size_t bs = pool_block_size(&pool);
    size_t cap = pool_capacity(&pool);
    unsigned char *a = pool_alloc(&pool);
    ASSERT_NOT_NULL(a);
    int on_stack = 0;
    size_t before = pool_free_count(&pool);

    EXPECT_EQ_INT(POOL_ERR_ARG, pool_free(NULL, a));
    EXPECT_EQ_INT(POOL_ERR_ARG, pool_free(&pool, NULL));
    EXPECT_EQ_INT(POOL_ERR_RANGE, pool_free(&pool, &on_stack));
    EXPECT_EQ_INT(POOL_ERR_RANGE, pool_free(&pool, buf() - POOL_ALIGN));   /* just below */
    EXPECT_EQ_INT(POOL_ERR_RANGE, pool_free(&pool, buf() + cap * bs));     /* one past */
    EXPECT_EQ_UINT(before, pool_free_count(&pool));
    EXPECT_EQ_INT(POOL_OK, pool_free(&pool, a));
}

TEST(r4_free_rejects_pointers_into_the_middle_of_a_block)
{
    reset_arena();
    ASSERT_EQ_INT(POOL_OK, pool_init(&pool, buf(), BUF_BYTES, 32u));
    size_t bs = pool_block_size(&pool);
    unsigned char *a = pool_alloc(&pool);
    unsigned char *b = pool_alloc(&pool);
    ASSERT_NOT_NULL(b);
    size_t before = pool_free_count(&pool);
    EXPECT_EQ_INT(POOL_ERR_ALIGN, pool_free(&pool, a + 1));
    EXPECT_EQ_INT(POOL_ERR_ALIGN, pool_free(&pool, b + bs / 2u));
    EXPECT_EQ_INT(POOL_ERR_ALIGN, pool_free(&pool, b + bs - 1u));
    EXPECT_EQ_UINT(before, pool_free_count(&pool));
}

TEST(r4_double_free_is_rejected_and_harmless)
{
    reset_arena();
    ASSERT_EQ_INT(POOL_OK, pool_init(&pool, buf(), BUF_BYTES, 32u));
    size_t cap = pool_capacity(&pool);
    void *a = pool_alloc(&pool);
    void *b = pool_alloc(&pool);
    ASSERT_NOT_NULL(b);
    ASSERT_EQ_INT(POOL_OK, pool_free(&pool, a));
    EXPECT_EQ_INT(POOL_ERR_DOUBLE_FREE, pool_free(&pool, a));
    ASSERT_EQ_INT(POOL_OK, pool_free(&pool, b));
    EXPECT_EQ_INT(POOL_ERR_DOUBLE_FREE, pool_free(&pool, a)); /* not at the list head now */
    EXPECT_EQ_INT(POOL_ERR_DOUBLE_FREE, pool_free(&pool, b));
    EXPECT_EQ_UINT(cap, pool_free_count(&pool));

    /* A block that was never allocated is free too. */
    unsigned char *never = buf() + (cap - 1u) * pool_block_size(&pool);
    EXPECT_EQ_INT(POOL_ERR_DOUBLE_FREE, pool_free(&pool, never));

    /* If a double free had corrupted the list, the pool would now hand out the same
     * block twice or more than `cap` blocks. */
    unsigned char seen[BUF_BYTES / sizeof(void *)] = {0};
    for (size_t i = 0; i < cap; i++) {
        size_t idx = index_of(pool_alloc(&pool), pool_block_size(&pool));
        ASSERT_TRUE(idx < cap);
        ASSERT_EQ_UINT(0, seen[idx]);
        seen[idx] = 1;
    }
    EXPECT_NULL(pool_alloc(&pool));
}

/* ---- R5: accounting ----------------------------------------------------------------- */

TEST(r5_min_free_is_a_low_water_mark)
{
    reset_arena();
    ASSERT_EQ_INT(POOL_OK, pool_init(&pool, buf(), 8u * 4u * POOL_ALIGN, 4u * POOL_ALIGN));
    ASSERT_EQ_UINT(8, pool_capacity(&pool));
    void *held[8];
    for (size_t i = 0; i < 5; i++) {
        held[i] = pool_alloc(&pool);
    }
    EXPECT_EQ_UINT(3, pool_free_count(&pool));
    EXPECT_EQ_UINT(3, pool_min_free(&pool));
    for (size_t i = 0; i < 5; i++) {
        EXPECT_EQ_INT(POOL_OK, pool_free(&pool, held[i]));
    }
    EXPECT_EQ_UINT(8, pool_free_count(&pool));
    EXPECT_EQ_UINT(3, pool_min_free(&pool)); /* freeing never raises the mark */
    for (size_t i = 0; i < 6; i++) {
        held[i] = pool_alloc(&pool);
    }
    EXPECT_EQ_UINT(2, pool_min_free(&pool));
    (void)pool_alloc(&pool);
    (void)pool_alloc(&pool);
    EXPECT_NULL(pool_alloc(&pool)); /* all eight are out: the mark has reached 0 */
    EXPECT_EQ_UINT(0, pool_min_free(&pool));
}

TEST(r5_accessors_tolerate_null)
{
    EXPECT_EQ_UINT(0, pool_capacity(NULL));
    EXPECT_EQ_UINT(0, pool_free_count(NULL));
    EXPECT_EQ_UINT(0, pool_min_free(NULL));
    EXPECT_EQ_UINT(0, pool_block_size(NULL));
}

TEST(r5_reinit_starts_from_scratch)
{
    reset_arena();
    ASSERT_EQ_INT(POOL_OK, pool_init(&pool, buf(), BUF_BYTES, 16u));
    (void)pool_alloc(&pool);
    (void)pool_alloc(&pool);
    ASSERT_EQ_INT(POOL_OK, pool_init(&pool, buf(), BUF_BYTES, 64u));
    size_t cap = BUF_BYTES / round_up(64u, POOL_ALIGN);
    EXPECT_EQ_UINT(cap, pool_capacity(&pool));
    EXPECT_EQ_UINT(cap, pool_free_count(&pool));
    EXPECT_EQ_UINT(cap, pool_min_free(&pool));
    EXPECT_EQ_PTR(buf(), pool_alloc(&pool));
}

/* ---- everything together ------------------------------------------------------------ */

/* xorshift32 with a fixed seed: the same "random" sequence on every run and machine. */
static uint32_t rng_state = 0x1234ABCDu;
static uint32_t rng_next(void)
{
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    return rng_state;
}

TEST(stress_matches_a_shadow_model)
{
    enum { STEPS = 50000 };
    reset_arena();
    ASSERT_EQ_INT(POOL_OK, pool_init(&pool, buf(), BUF_BYTES, 24u));
    size_t bs = pool_block_size(&pool);
    size_t cap = pool_capacity(&pool);
    unsigned char in_use[BUF_BYTES / sizeof(void *)] = {0}; /* the model: who is out */
    size_t used = 0;
    ASSERT_TRUE(cap > 0u && cap <= sizeof in_use);

    for (int step = 0; step < STEPS; step++) {
        size_t idx = rng_next() % cap;
        unsigned char *block = buf() + idx * bs;
        if (rng_next() % 2u == 0u) {
            unsigned char *p = pool_alloc(&pool);
            if (used == cap) {
                ASSERT_TRUE(p == NULL);
            } else {
                size_t got = index_of(p, bs);
                ASSERT_TRUE(got < cap);          /* a real block of this pool */
                ASSERT_EQ_UINT(0, in_use[got]);  /* ...that was not already handed out */
                in_use[got] = 1;
                used++;
                memset(p, 0xEE, bs);
            }
        } else if (in_use[idx]) {
            ASSERT_EQ_INT(POOL_OK, pool_free(&pool, block));
            in_use[idx] = 0;
            used--;
        } else {
            ASSERT_EQ_INT(POOL_ERR_DOUBLE_FREE, pool_free(&pool, block));
        }
        ASSERT_EQ_UINT(cap - used, pool_free_count(&pool));
    }
    EXPECT_TRUE(guards_intact());
}

int main(void)
{
    RUN_TEST(r1_init_reports_capacity_and_block_size);
    RUN_TEST(r1_block_size_is_rounded_up_to_alignment_and_pointer_size);
    RUN_TEST(r1_init_rejects_unusable_arguments);
    RUN_TEST(r1_exact_fit_buffer_gives_one_block);
    RUN_TEST(r1_unaligned_buffer_is_aligned_and_capacity_shrinks);
    RUN_TEST(r2_fresh_pool_hands_out_blocks_in_address_order);
    RUN_TEST(r2_exhausted_pool_returns_null_and_stays_usable);
    RUN_TEST(r3_blocks_are_fully_writable_and_do_not_overlap);
    RUN_TEST(r4_most_recently_freed_block_is_reused_first);
    RUN_TEST(r4_free_rejects_null_and_foreign_pointers);
    RUN_TEST(r4_free_rejects_pointers_into_the_middle_of_a_block);
    RUN_TEST(r4_double_free_is_rejected_and_harmless);
    RUN_TEST(r5_min_free_is_a_low_water_mark);
    RUN_TEST(r5_accessors_tolerate_null);
    RUN_TEST(r5_reinit_starts_from_scratch);
    RUN_TEST(stress_matches_a_shadow_model);
    return UTEST_REPORT();
}

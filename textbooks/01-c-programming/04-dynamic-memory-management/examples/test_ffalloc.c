/**
 * @file test_ffalloc.c
 * @brief Unit tests for the first-fit allocator. Run with: make test
 *
 * Every test finishes with ff_check(): an allocator bug usually corrupts the structure long
 * before it produces a visibly wrong pointer.
 */
#include "ffalloc.h"
#include "utest.h"

#include <stdalign.h>

#define HEAP_BYTES 1024u

/* max_align_t storage guarantees the buffer itself starts suitably aligned. */
static max_align_t storage[HEAP_BYTES / sizeof(max_align_t)];
static ff_heap_t heap;

static void fresh_heap(void)
{
    memset(storage, 0xA5, sizeof storage); /* garbage: the allocator must not rely on zeros */
    (void)ff_init(&heap, storage, sizeof storage);
}

static size_t free_bytes(void)
{
    ff_stats_t s;
    ff_get_stats(&heap, &s);
    return s.free_bytes;
}

static size_t free_blocks(void)
{
    ff_stats_t s;
    ff_get_stats(&heap, &s);
    return s.free_blocks;
}

TEST(init_rejects_bad_arguments)
{
    ff_heap_t h;
    unsigned char tiny[8];
    EXPECT_FALSE(ff_init(NULL, storage, sizeof storage));
    EXPECT_FALSE(ff_init(&h, NULL, 100));
    EXPECT_FALSE(ff_init(&h, tiny, sizeof tiny)); /* cannot hold header + payload */
}

TEST(init_creates_one_free_block)
{
    fresh_heap();
    ff_stats_t s;
    ff_get_stats(&heap, &s);
    EXPECT_EQ_UINT(sizeof storage, s.heap_bytes);
    EXPECT_EQ_UINT(sizeof storage, s.free_bytes);
    EXPECT_EQ_UINT(1, s.free_blocks);
    EXPECT_EQ_UINT(0, s.used_blocks);
    EXPECT_EQ_UINT(sizeof storage - ff_header_size(), s.largest_free);
    EXPECT_TRUE(ff_check(&heap));
}

TEST(init_aligns_an_unaligned_buffer)
{
    static max_align_t raw[16];
    ff_heap_t h;
    unsigned char *odd = (unsigned char *)raw + 1; /* deliberately misaligned start */
    ASSERT_TRUE(ff_init(&h, odd, sizeof raw - 1));
    void *p = ff_alloc(&h, 8);
    ASSERT_NOT_NULL(p);
    EXPECT_EQ_UINT(0, (uintptr_t)p % alignof(max_align_t));
    EXPECT_TRUE(ff_check(&h));
}

TEST(alloc_returns_aligned_distinct_writable_blocks)
{
    fresh_heap();
    unsigned char *p[8];
    for (size_t i = 0; i < 8; i++) {
        p[i] = ff_alloc(&heap, 10 + i * 7);
        ASSERT_NOT_NULL(p[i]);
        EXPECT_EQ_UINT(0, (uintptr_t)p[i] % alignof(max_align_t));
        memset(p[i], (int)(0x10 + i), 10 + i * 7); /* fill the whole payload */
    }
    for (size_t i = 0; i < 8; i++) { /* nobody's fill reached anybody else's payload */
        for (size_t k = 0; k < 10 + i * 7; k++) {
            ASSERT_EQ_UINT(0x10 + i, p[i][k]);
        }
    }
    EXPECT_TRUE(ff_check(&heap)); /* ...nor any header */
}

TEST(alloc_zero_and_overflowing_sizes_fail)
{
    fresh_heap();
    EXPECT_NULL(ff_alloc(&heap, 0));
    EXPECT_NULL(ff_alloc(&heap, SIZE_MAX));
    EXPECT_NULL(ff_alloc(&heap, SIZE_MAX - 8));
    EXPECT_NULL(ff_alloc(&heap, sizeof storage)); /* no room for the header */
    EXPECT_EQ_UINT(sizeof storage, free_bytes());
    EXPECT_TRUE(ff_check(&heap));
}

TEST(alloc_until_exhausted_then_null)
{
    fresh_heap();
    size_t n = 0;
    while (ff_alloc(&heap, 16) != NULL) {
        n++;
    }
    EXPECT_EQ_UINT(sizeof storage / (ff_header_size() + 16u), n);
    EXPECT_EQ_UINT(0, free_bytes());
    EXPECT_NULL(ff_alloc(&heap, 1));
    EXPECT_TRUE(ff_check(&heap));
}

TEST(whole_heap_can_be_one_allocation)
{
    fresh_heap();
    void *p = ff_alloc(&heap, sizeof storage - ff_header_size());
    ASSERT_NOT_NULL(p);
    EXPECT_EQ_UINT(0, free_blocks());
    EXPECT_TRUE(ff_free(&heap, p));
    EXPECT_EQ_UINT(1, free_blocks());
    EXPECT_TRUE(ff_check(&heap));
}

TEST(split_is_skipped_when_remainder_is_too_small)
{
    fresh_heap();
    /* Leave a remainder smaller than a minimum block: it must be absorbed, not orphaned. */
    size_t almost = sizeof storage - ff_header_size() - alignof(max_align_t);
    void *p = ff_alloc(&heap, almost);
    ASSERT_NOT_NULL(p);
    EXPECT_EQ_UINT(0, free_bytes());
    EXPECT_TRUE(ff_check(&heap));
}

TEST(free_null_is_a_no_op)
{
    fresh_heap();
    EXPECT_TRUE(ff_free(&heap, NULL));
    EXPECT_EQ_UINT(sizeof storage, free_bytes());
}

TEST(free_coalesces_with_next_block)
{
    fresh_heap();
    void *a = ff_alloc(&heap, 32);
    void *b = ff_alloc(&heap, 32);
    void *guard = ff_alloc(&heap, 32);
    ASSERT_NOT_NULL(guard);
    EXPECT_TRUE(ff_free(&heap, b));
    EXPECT_TRUE(ff_free(&heap, a)); /* a's next neighbour (b) is free */
    EXPECT_EQ_UINT(2, free_blocks()); /* [a+b] and the tail, separated by guard */
    EXPECT_TRUE(ff_check(&heap));
}

TEST(free_coalesces_with_previous_block)
{
    fresh_heap();
    void *a = ff_alloc(&heap, 32);
    void *b = ff_alloc(&heap, 32);
    void *guard = ff_alloc(&heap, 32);
    ASSERT_NOT_NULL(guard);
    EXPECT_TRUE(ff_free(&heap, a));
    EXPECT_TRUE(ff_free(&heap, b)); /* b's previous neighbour (a) is free */
    EXPECT_EQ_UINT(2, free_blocks());
    EXPECT_TRUE(ff_check(&heap));
}

TEST(free_coalesces_on_both_sides)
{
    fresh_heap();
    void *a = ff_alloc(&heap, 32);
    void *b = ff_alloc(&heap, 32);
    void *c = ff_alloc(&heap, 32);
    void *guard = ff_alloc(&heap, 32);
    ASSERT_NOT_NULL(guard);
    EXPECT_TRUE(ff_free(&heap, a));
    EXPECT_TRUE(ff_free(&heap, c));
    EXPECT_EQ_UINT(3, free_blocks()); /* a, c, tail */
    EXPECT_TRUE(ff_free(&heap, b));   /* bridges a and c */
    EXPECT_EQ_UINT(2, free_blocks());
    /* The merged block must be usable as one piece. */
    EXPECT_NOT_NULL(ff_alloc(&heap, 3u * 32u + 2u * ff_header_size()));
    EXPECT_TRUE(ff_check(&heap));
}

TEST(double_free_is_rejected)
{
    fresh_heap();
    void *a = ff_alloc(&heap, 40);
    void *guard = ff_alloc(&heap, 40);
    ASSERT_NOT_NULL(guard);
    EXPECT_TRUE(ff_free(&heap, a));
    size_t before = free_bytes();
    EXPECT_FALSE(ff_free(&heap, a));
    EXPECT_EQ_UINT(before, free_bytes());
    EXPECT_TRUE(ff_check(&heap));
}

TEST(invalid_pointers_are_rejected)
{
    fresh_heap();
    unsigned char *a = ff_alloc(&heap, 64);
    ASSERT_NOT_NULL(a);
    int on_stack = 0;
    static int in_static;
    size_t before = free_bytes();
    EXPECT_FALSE(ff_free(&heap, &on_stack));
    EXPECT_FALSE(ff_free(&heap, &in_static));
    EXPECT_FALSE(ff_free(&heap, a + 1));                      /* misaligned interior */
    EXPECT_FALSE(ff_free(&heap, (unsigned char *)storage));   /* before the first payload */
    EXPECT_FALSE(ff_free(&heap, (unsigned char *)storage + sizeof storage)); /* one past */
    EXPECT_EQ_UINT(before, free_bytes());
    EXPECT_TRUE(ff_free(&heap, a));
    EXPECT_TRUE(ff_check(&heap));
}

TEST(freeing_everything_restores_one_block)
{
    fresh_heap();
    void *p[12];
    for (size_t i = 0; i < 12; i++) {
        p[i] = ff_alloc(&heap, 8 + i * 5);
        ASSERT_NOT_NULL(p[i]);
    }
    /* Free in a scrambled order (5 is coprime with 12, so every index is hit once). */
    for (size_t i = 0; i < 12; i++) {
        EXPECT_TRUE(ff_free(&heap, p[(i * 5u) % 12u]));
        ASSERT_TRUE(ff_check(&heap));
    }
    EXPECT_EQ_UINT(1, free_blocks());
    EXPECT_EQ_UINT(sizeof storage, free_bytes());
}

/* xorshift32: a fixed seed makes the "random" stress test fully deterministic. */
static uint32_t rng_state = 0x2545F491u;
static uint32_t rng_next(void)
{
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    return rng_state;
}

TEST(stress_random_alloc_free_keeps_invariants)
{
    enum { SLOTS = 24, STEPS = 20000 };
    unsigned char *ptr[SLOTS] = {0};
    size_t len[SLOTS] = {0};
    fresh_heap();
    for (int step = 0; step < STEPS; step++) {
        size_t i = rng_next() % SLOTS;
        if (ptr[i] == NULL) {
            len[i] = 1u + rng_next() % 120u;
            ptr[i] = ff_alloc(&heap, len[i]); /* may fail when fragmented: that is legal */
            if (ptr[i] != NULL) {
                memset(ptr[i], (int)(i + 1u), len[i]);
            }
        } else {
            for (size_t k = 0; k < len[i]; k++) { /* payload survived everyone else */
                ASSERT_EQ_UINT(i + 1u, ptr[i][k]);
            }
            ASSERT_TRUE(ff_free(&heap, ptr[i]));
            ptr[i] = NULL;
        }
        ASSERT_TRUE(ff_check(&heap));
    }
    for (size_t i = 0; i < SLOTS; i++) {
        EXPECT_TRUE(ff_free(&heap, ptr[i])); /* NULL entries are accepted */
    }
    EXPECT_EQ_UINT(1, free_blocks());
    EXPECT_EQ_UINT(sizeof storage, free_bytes());
}

int main(void)
{
    RUN_TEST(init_rejects_bad_arguments);
    RUN_TEST(init_creates_one_free_block);
    RUN_TEST(init_aligns_an_unaligned_buffer);
    RUN_TEST(alloc_returns_aligned_distinct_writable_blocks);
    RUN_TEST(alloc_zero_and_overflowing_sizes_fail);
    RUN_TEST(alloc_until_exhausted_then_null);
    RUN_TEST(whole_heap_can_be_one_allocation);
    RUN_TEST(split_is_skipped_when_remainder_is_too_small);
    RUN_TEST(free_null_is_a_no_op);
    RUN_TEST(free_coalesces_with_next_block);
    RUN_TEST(free_coalesces_with_previous_block);
    RUN_TEST(free_coalesces_on_both_sides);
    RUN_TEST(double_free_is_rejected);
    RUN_TEST(invalid_pointers_are_rejected);
    RUN_TEST(freeing_everything_restores_one_block);
    RUN_TEST(stress_random_alloc_free_keeps_invariants);
    return UTEST_REPORT();
}

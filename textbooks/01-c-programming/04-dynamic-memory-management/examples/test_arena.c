/**
 * @file test_arena.c
 * @brief Unit tests for the bump allocator. Run with: make test
 */
#include "arena.h"
#include "utest.h"

#include <stdalign.h>

static max_align_t storage[64 / sizeof(max_align_t) * 4]; /* 256 bytes, well aligned */
static arena_t arena;

TEST(alloc_bumps_and_aligns)
{
    arena_init(&arena, storage, sizeof storage);
    char *c = arena_alloc(&arena, 1, 1);
    double *d = arena_alloc(&arena, sizeof *d, alignof(double));
    ASSERT_NOT_NULL(c);
    ASSERT_NOT_NULL(d);
    EXPECT_EQ_PTR((unsigned char *)storage, c);
    EXPECT_EQ_UINT(0, (uintptr_t)d % alignof(double));
    EXPECT_TRUE((unsigned char *)d > (unsigned char *)c); /* later request, higher address */
    *c = 'x';
    *d = 2.5;
    EXPECT_EQ_INT('x', *c);
}

TEST(alloc_rejects_bad_requests)
{
    arena_init(&arena, storage, sizeof storage);
    EXPECT_NULL(arena_alloc(&arena, 0, 8));
    EXPECT_NULL(arena_alloc(&arena, 8, 0));
    EXPECT_NULL(arena_alloc(&arena, 8, 3)); /* not a power of two */
    EXPECT_NULL(arena_alloc(&arena, sizeof storage + 1u, 1));
    EXPECT_NULL(arena_alloc(&arena, SIZE_MAX, 1)); /* must not wrap around */
    EXPECT_EQ_UINT(0, arena.used);
}

TEST(exact_fit_then_exhausted)
{
    arena_init(&arena, storage, sizeof storage);
    EXPECT_NOT_NULL(arena_alloc(&arena, sizeof storage, 1));
    EXPECT_EQ_UINT(0, arena_remaining(&arena));
    EXPECT_NULL(arena_alloc(&arena, 1, 1));
}

TEST(mark_and_release_reuse_the_same_bytes)
{
    arena_init(&arena, storage, sizeof storage);
    void *keep = arena_alloc(&arena, 32, 8);
    arena_mark_t m = arena_mark(&arena);
    void *tmp1 = arena_alloc(&arena, 64, 8);
    arena_release(&arena, m);
    void *tmp2 = arena_alloc(&arena, 64, 8);
    ASSERT_NOT_NULL(keep);
    EXPECT_EQ_PTR(tmp1, tmp2);         /* scratch space is recycled, never fragmented */
    EXPECT_EQ_UINT(32u + 64u, arena.peak);
    arena_release(&arena, 10000u);     /* bogus mark beyond `used`: ignored */
    EXPECT_EQ_UINT(32u + 64u, arena.used);
}

TEST(reset_discards_everything_but_keeps_peak)
{
    arena_init(&arena, storage, sizeof storage);
    (void)arena_alloc(&arena, 100, 4);
    arena_reset(&arena);
    EXPECT_EQ_UINT(0, arena.used);
    EXPECT_EQ_UINT(100, arena.peak);
    EXPECT_EQ_PTR((unsigned char *)storage, arena_alloc(&arena, 1, 1));
}

TEST(unaligned_buffer_still_yields_aligned_objects)
{
    arena_t a;
    arena_init(&a, (unsigned char *)storage + 1, sizeof storage - 1u);
    uint32_t *w = ARENA_NEW(&a, uint32_t);
    ASSERT_NOT_NULL(w);
    EXPECT_EQ_UINT(0, (uintptr_t)w % alignof(uint32_t));
    *w = 0xDEADBEEFu;
    EXPECT_EQ_UINT(0xDEADBEEFu, *w);
}

int main(void)
{
    RUN_TEST(alloc_bumps_and_aligns);
    RUN_TEST(alloc_rejects_bad_requests);
    RUN_TEST(exact_fit_then_exhausted);
    RUN_TEST(mark_and_release_reuse_the_same_bytes);
    RUN_TEST(reset_discards_everything_but_keeps_peak);
    RUN_TEST(unaligned_buffer_still_yields_aligned_objects);
    return UTEST_REPORT();
}

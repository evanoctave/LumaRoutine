/**
 * @file ex08_aligned_malloc.c
 * @brief Exercise 8: an aligned allocator built on plain malloc/free.
 *
 * Idea: over-allocate, pick the first suitably aligned address that leaves room for one
 * pointer in front of it, and store the pointer malloc really returned in that slot so
 * aligned_free() can find it again.
 *
 *   raw (from malloc)                    user (returned)
 *   v                                    v
 *   | ...padding... | saved raw pointer | size bytes ................ |
 *                   ^ user - sizeof(void *)
 */
#include "cnt_alloc.h"
#include "utest.h"

#include <stdalign.h>
#include <stdint.h>
#include <string.h>

/**
 * Allocate @p size bytes at an address that is a multiple of @p align.
 *
 * @param align  a power of two (any power of two, including ones smaller than a pointer).
 * @return the block (release with aligned_free(), never with free()), or NULL if @p align
 *         is not a power of two, @p size is 0, the size computation overflows, or memory
 *         ran out.
 */
static void *aligned_malloc(size_t align, size_t size)
{
    if (size == 0u || align == 0u || (align & (align - 1u)) != 0u) {
        return NULL;
    }
    /* Worst case: sizeof(void *) for the slot plus align - 1 bytes of padding. */
    size_t extra = sizeof(void *) + (align - 1u);
    if (extra < align || size > SIZE_MAX - extra) {
        return NULL;
    }
    unsigned char *raw = cnt_malloc(size + extra);
    if (raw == NULL) {
        return NULL;
    }
    /* First aligned address at or after raw + sizeof(void *). */
    uintptr_t start = (uintptr_t)raw + sizeof(void *);
    uintptr_t aligned = (start + (align - 1u)) & ~(uintptr_t)(align - 1u);
    unsigned char *user = raw + (aligned - (uintptr_t)raw);

    /* The slot may be misaligned for a void * when align < alignof(void *), so store the
     * pointer with memcpy instead of through a void ** lvalue. */
    memcpy(user - sizeof(void *), &raw, sizeof raw);
    return user;
}

/** Release a block from aligned_malloc(). aligned_free(NULL) does nothing. */
static void aligned_free(void *ptr)
{
    if (ptr == NULL) {
        return;
    }
    void *raw;
    memcpy(&raw, (unsigned char *)ptr - sizeof(void *), sizeof raw);
    cnt_free(raw);
}

TEST(returns_requested_alignment_for_many_powers_of_two)
{
    cnt_reset();
    for (size_t align = 1; align <= 4096u; align *= 2u) {
        for (size_t size = 1; size <= 100u; size += 33u) {
            unsigned char *p = aligned_malloc(align, size);
            ASSERT_NOT_NULL(p);
            EXPECT_EQ_UINT(0, (uintptr_t)p % align);
            memset(p, 0x5A, size); /* ASan checks that all `size` bytes are ours */
            aligned_free(p);
        }
    }
    EXPECT_EQ_INT(0, cnt_live());
}

TEST(blocks_do_not_overlap_their_bookkeeping)
{
    cnt_reset();
    unsigned char *a = aligned_malloc(64, 64);
    unsigned char *b = aligned_malloc(64, 64);
    ASSERT_NOT_NULL(a);
    ASSERT_NOT_NULL(b);
    memset(a, 0x11, 64);
    memset(b, 0x22, 64);
    aligned_free(a); /* would crash or trip ASan if memset had hit the saved pointer */
    aligned_free(b);
    EXPECT_EQ_INT(0, cnt_live());
}

TEST(rejects_bad_arguments)
{
    cnt_reset();
    EXPECT_NULL(aligned_malloc(0, 16));
    EXPECT_NULL(aligned_malloc(3, 16));
    EXPECT_NULL(aligned_malloc(48, 16));
    EXPECT_NULL(aligned_malloc(16, 0));
    EXPECT_NULL(aligned_malloc(16, SIZE_MAX));
    EXPECT_NULL(aligned_malloc(16, SIZE_MAX - 16u));
    EXPECT_EQ_INT(0, cnt_attempts());
}

TEST(allocation_failure_and_null_free)
{
    cnt_reset();
    cnt_fail_after(0);
    EXPECT_NULL(aligned_malloc(32, 100));
    aligned_free(NULL);
    EXPECT_EQ_INT(0, cnt_live());
}

int main(void)
{
    RUN_TEST(returns_requested_alignment_for_many_powers_of_two);
    RUN_TEST(blocks_do_not_overlap_their_bookkeeping);
    RUN_TEST(rejects_bad_arguments);
    RUN_TEST(allocation_failure_and_null_free);
    return UTEST_REPORT();
}

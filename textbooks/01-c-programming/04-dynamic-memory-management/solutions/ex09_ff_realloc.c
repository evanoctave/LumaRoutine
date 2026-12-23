/**
 * @file ex09_ff_realloc.c
 * @brief Exercise 9: ff_realloc() for the chapter's first-fit allocator.
 *
 * ff_realloc needs the allocator's private header layout, so this file includes ffalloc.c
 * textually (a "unity" include). In a real project the function would simply be added to
 * ffalloc.c and declared in ffalloc.h.
 */
#include "../examples/ffalloc.c"

#include "utest.h"

/**
 * Resize a block, with the semantics of realloc:
 *   - ptr == NULL        behaves like ff_alloc(heap, size);
 *   - size == 0          rejected: returns NULL and leaves the block allocated (the caller
 *                        frees explicitly; this avoids realloc's zero-size ambiguity);
 *   - success            returns the (possibly moved) block; the first min(old, new) payload
 *                        bytes are preserved; a moved block's old address is released;
 *   - failure            returns NULL and the original block is untouched and still owned.
 */
static void *ff_realloc(ff_heap_t *heap, void *ptr, size_t size)
{
    if (ptr == NULL) {
        return ff_alloc(heap, size);
    }
    if (heap == NULL || size == 0u || size > SIZE_MAX - FF_HDR - (FF_ALIGN - 1u)) {
        return NULL;
    }
    struct ff_block *b = (struct ff_block *)(void *)((unsigned char *)ptr - FF_HDR);
    size_t old = block_size(b);
    size_t need = FF_HDR + (size + FF_ALIGN - 1u) / FF_ALIGN * FF_ALIGN;

    /* Case 1: shrinking (or same size). Give the tail back if it can form a block. */
    if (need <= old) {
        if (old - need >= FF_MIN_BLOCK) {
            struct ff_block *tail = (struct ff_block *)(void *)((unsigned char *)b + need);
            b->size = need | FF_USED;
            tail->size = (old - need) | FF_USED; /* dress the tail as an allocated block */
            tail->next = NULL;
            (void)ff_free(heap, (unsigned char *)tail + FF_HDR); /* ...and free it: this
                                                    reuses the coalescing code unchanged */
        }
        return ptr;
    }

    /* Case 2: growing in place. Possible when the block that follows is free and the two
     * together are big enough. Find that block and the link that points at it. */
    struct ff_block **link = &heap->free_list;
    while (*link != NULL && (const unsigned char *)*link < block_end(b)) {
        link = &(*link)->next;
    }
    struct ff_block *next = *link;
    if (next != NULL && (const unsigned char *)next == block_end(b) &&
        old + next->size >= need) {
        size_t combined = old + next->size;
        if (combined - need >= FF_MIN_BLOCK) {
            struct ff_block *rest = (struct ff_block *)(void *)((unsigned char *)b + need);
            rest->size = combined - need;
            rest->next = next->next;
            *link = rest; /* the remainder takes the neighbour's place in the list */
            b->size = need | FF_USED;
        } else {
            *link = next->next; /* absorb the whole neighbour */
            b->size = combined | FF_USED;
        }
        return ptr; /* no copy, address unchanged */
    }

    /* Case 3: move. Allocate first; only when that succeeded copy and release the old
     * block, so a failure leaves the caller's data exactly where it was. */
    void *fresh = ff_alloc(heap, size);
    if (fresh == NULL) {
        return NULL;
    }
    memcpy(fresh, ptr, old - FF_HDR); /* old payload capacity; the new block is larger */
    (void)ff_free(heap, ptr);
    return fresh;
}

static max_align_t storage[1024 / sizeof(max_align_t)];
static ff_heap_t heap;

static void fresh_heap(void)
{
    memset(storage, 0xA5, sizeof storage);
    (void)ff_init(&heap, storage, sizeof storage);
}

static size_t free_bytes(void)
{
    ff_stats_t s;
    ff_get_stats(&heap, &s);
    return s.free_bytes;
}

TEST(null_pointer_behaves_like_alloc)
{
    fresh_heap();
    void *p = ff_realloc(&heap, NULL, 40);
    ASSERT_NOT_NULL(p);
    EXPECT_TRUE(ff_free(&heap, p));
    EXPECT_TRUE(ff_check(&heap));
}

TEST(zero_size_is_rejected_and_block_survives)
{
    fresh_heap();
    char *p = ff_alloc(&heap, 16);
    ASSERT_NOT_NULL(p);
    strcpy(p, "keep");
    EXPECT_NULL(ff_realloc(&heap, p, 0));
    EXPECT_EQ_STR("keep", p);
    EXPECT_TRUE(ff_free(&heap, p));
}

TEST(shrink_keeps_address_and_returns_the_tail)
{
    fresh_heap();
    char *p = ff_alloc(&heap, 200);
    void *guard = ff_alloc(&heap, 16);
    ASSERT_NOT_NULL(guard);
    memset(p, 'q', 200);
    size_t before = free_bytes();
    char *q = ff_realloc(&heap, p, 40);
    EXPECT_EQ_PTR(p, q);
    EXPECT_TRUE(free_bytes() > before); /* the tail became a free block */
    for (size_t i = 0; i < 40; i++) {
        ASSERT_EQ_INT('q', q[i]);
    }
    EXPECT_TRUE(ff_check(&heap));
}

TEST(grow_in_place_when_next_block_is_free)
{
    fresh_heap();
    char *p = ff_alloc(&heap, 32); /* the rest of the heap is one free block after p */
    ASSERT_NOT_NULL(p);
    memset(p, 'g', 32);
    char *q = ff_realloc(&heap, p, 300);
    EXPECT_EQ_PTR(p, q); /* extended without moving */
    for (size_t i = 0; i < 32; i++) {
        ASSERT_EQ_INT('g', q[i]);
    }
    memset(q, 'h', 300);
    EXPECT_TRUE(ff_check(&heap));
    EXPECT_TRUE(ff_free(&heap, q));
    EXPECT_EQ_UINT(sizeof storage, free_bytes());
}

TEST(grow_in_place_absorbing_the_whole_neighbour)
{
    fresh_heap();
    char *a = ff_alloc(&heap, 32);
    char *b = ff_alloc(&heap, 32);
    void *guard = ff_alloc(&heap, 32);
    ASSERT_NOT_NULL(guard);
    EXPECT_TRUE(ff_free(&heap, b)); /* a hole exactly one block wide after a */
    char *q = ff_realloc(&heap, a, 32u + ff_header_size() + 32u); /* a + the hole */
    EXPECT_EQ_PTR(a, q);
    EXPECT_TRUE(ff_check(&heap));
}

TEST(grow_by_moving_preserves_contents_and_frees_the_old_block)
{
    fresh_heap();
    char *a = ff_alloc(&heap, 32);
    void *guard = ff_alloc(&heap, 32); /* blocks in-place growth */
    ASSERT_NOT_NULL(guard);
    for (int i = 0; i < 32; i++) {
        a[i] = (char)i;
    }
    char *q = ff_realloc(&heap, a, 200);
    ASSERT_NOT_NULL(q);
    EXPECT_TRUE(q != a);
    for (int i = 0; i < 32; i++) {
        ASSERT_EQ_INT(i, q[i]);
    }
    EXPECT_FALSE(ff_free(&heap, a)); /* the old address is free now: a double free */
    EXPECT_TRUE(ff_check(&heap));
}

TEST(failed_grow_leaves_the_original_untouched)
{
    fresh_heap();
    char *a = ff_alloc(&heap, 32);
    void *guard = ff_alloc(&heap, 32);
    ASSERT_NOT_NULL(guard);
    strcpy(a, "still here");
    size_t before = free_bytes();
    EXPECT_NULL(ff_realloc(&heap, a, 4096)); /* larger than the whole heap */
    EXPECT_NULL(ff_realloc(&heap, a, SIZE_MAX));
    EXPECT_EQ_STR("still here", a);
    EXPECT_EQ_UINT(before, free_bytes());
    EXPECT_TRUE(ff_free(&heap, a));
    EXPECT_TRUE(ff_check(&heap));
}

int main(void)
{
    RUN_TEST(null_pointer_behaves_like_alloc);
    RUN_TEST(zero_size_is_rejected_and_block_survives);
    RUN_TEST(shrink_keeps_address_and_returns_the_tail);
    RUN_TEST(grow_in_place_when_next_block_is_free);
    RUN_TEST(grow_in_place_absorbing_the_whole_neighbour);
    RUN_TEST(grow_by_moving_preserves_contents_and_frees_the_old_block);
    RUN_TEST(failed_grow_leaves_the_original_untouched);
    return UTEST_REPORT();
}

/**
 * @file pool.c
 * @brief Fixed-block memory pool - REFERENCE SOLUTION for the chapter 1.04 lab.
 *
 * Read this only after your own version passes (or after an honest attempt). NOTES.md in
 * this directory explains the decisions and the alternatives.
 */
#include "pool.h"

#include <stdint.h>
#include <string.h>

/* Set to 0 to make pool_free() O(1) at the price of not detecting double frees. */
#ifndef POOL_CHECK_DOUBLE_FREE
#define POOL_CHECK_DOUBLE_FREE 1
#endif

/* What a FREE block contains: nothing but the address of the next free block, stored in
 * its first sizeof(void *) bytes. An allocated block contains only the caller's data.
 *
 * The link is read and written with memcpy instead of through a `struct node *`. The
 * caller's buffer has a declared type of its own (an array of unsigned char, say), and
 * accessing it through an lvalue of an unrelated struct type breaks the effective-type
 * ("strict aliasing") rule of C11 6.5p7. memcpy has no such restriction, and compilers
 * turn these fixed-size copies into a single load or store. See NOTES.md. */
static void *link_get(const void *block)
{
    void *next;
    memcpy(&next, block, sizeof next);
    return next;
}

static void link_set(void *block, void *next)
{
    memcpy(block, &next, sizeof next);
}

int pool_init(pool_t *pool, void *buffer, size_t buffer_size, size_t block_size)
{
    if (pool == NULL || buffer == NULL || block_size == 0u) {
        return POOL_ERR_ARG;
    }
    /* A free block must be able to hold a link. */
    if (block_size < sizeof(void *)) {
        block_size = sizeof(void *);
    }
    /* Round up to the alignment - but first make sure the rounding cannot wrap. */
    if (block_size > SIZE_MAX - (POOL_ALIGN - 1u)) {
        return POOL_ERR_ARG;
    }
    block_size = (block_size + POOL_ALIGN - 1u) / POOL_ALIGN * POOL_ALIGN;

    /* Skip to the first aligned address inside the buffer. */
    size_t skip = (size_t)((POOL_ALIGN - ((uintptr_t)buffer % POOL_ALIGN)) % POOL_ALIGN);
    if (buffer_size < skip) {
        return POOL_ERR_ARG;
    }
    size_t capacity = (buffer_size - skip) / block_size;
    if (capacity == 0u) {
        return POOL_ERR_ARG;
    }

    pool->base = (unsigned char *)buffer + skip;
    pool->block_size = block_size;
    pool->capacity = capacity;
    pool->free_count = capacity;
    pool->min_free = capacity;

    /* Thread the list through the blocks: block i links to block i + 1, the last to NULL.
     * Building it front to back makes a fresh pool hand out ascending addresses. */
    for (size_t i = 0; i < capacity; i++) {
        unsigned char *block = pool->base + i * block_size;
        link_set(block, (i + 1u < capacity) ? block + block_size : NULL);
    }
    pool->free_head = pool->base;
    return POOL_OK;
}

void *pool_alloc(pool_t *pool)
{
    if (pool == NULL || pool->free_head == NULL) {
        return NULL;
    }
    void *block = pool->free_head;
    pool->free_head = link_get(block); /* pop: the second free block becomes the first */
    pool->free_count--;
    if (pool->free_count < pool->min_free) {
        pool->min_free = pool->free_count;
    }
    return block;
}

int pool_free(pool_t *pool, void *block)
{
    if (pool == NULL || block == NULL) {
        return POOL_ERR_ARG;
    }
    /* Integer comparison: `block` may point anywhere, and relational operators on
     * pointers into different objects are undefined. */
    uintptr_t addr = (uintptr_t)block;
    uintptr_t lo = (uintptr_t)pool->base;
    uintptr_t hi = lo + pool->capacity * pool->block_size;
    if (addr < lo || addr >= hi) {
        return POOL_ERR_RANGE;
    }
    if ((addr - lo) % pool->block_size != 0u) {
        return POOL_ERR_ALIGN;
    }
#if POOL_CHECK_DOUBLE_FREE
    /* A block is free exactly when it is on the free list. O(number of free blocks). */
    for (const void *n = pool->free_head; n != NULL; n = link_get(n)) {
        if (n == block) {
            return POOL_ERR_DOUBLE_FREE;
        }
    }
#endif
    link_set(block, pool->free_head); /* push: the freed block becomes the first */
    pool->free_head = block;
    pool->free_count++;
    return POOL_OK;
}

size_t pool_capacity(const pool_t *pool)
{
    return (pool != NULL) ? pool->capacity : 0u;
}

size_t pool_free_count(const pool_t *pool)
{
    return (pool != NULL) ? pool->free_count : 0u;
}

size_t pool_min_free(const pool_t *pool)
{
    return (pool != NULL) ? pool->min_free : 0u;
}

size_t pool_block_size(const pool_t *pool)
{
    return (pool != NULL) ? pool->block_size : 0u;
}

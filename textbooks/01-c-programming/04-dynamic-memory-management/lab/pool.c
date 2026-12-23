/**
 * @file pool.c
 * @brief Fixed-block memory pool - LAB SKELETON. Your implementation goes here.
 *
 * Every function below is a stub that reports failure, so the project builds and
 * `make test` fails. Replace each TODO(lab) with working code until `make test` and
 * `make SAN=1 test` both pass. The contract for every function is in ../lab.md and pool.h.
 *
 * Rules: no malloc/calloc/realloc/free (the Makefile checks), no memory outside the
 * caller's buffer and the pool_t, no loops in pool_alloc().
 */
#include "pool.h"

#include <stdint.h>

int pool_init(pool_t *pool, void *buffer, size_t buffer_size, size_t block_size)
{
    /* TODO(lab): validate the arguments, compute the effective block size and the aligned
     * start of block 0, work out how many whole blocks fit, thread the free list through
     * the blocks, and initialise every member of *pool. */
    (void)pool;
    (void)buffer;
    (void)buffer_size;
    (void)block_size;
    return POOL_ERR_ARG;
}

void *pool_alloc(pool_t *pool)
{
    /* TODO(lab): pop the first block off the free list (constant time, no loop) and keep
     * free_count and min_free up to date. */
    (void)pool;
    return NULL;
}

int pool_free(pool_t *pool, void *block)
{
    /* TODO(lab): reject pointers that are not a currently allocated block of this pool
     * (which status for which case is specified in lab.md, R4), then push the block onto
     * the front of the free list. */
    (void)pool;
    (void)block;
    return POOL_ERR_ARG;
}

size_t pool_capacity(const pool_t *pool)
{
    /* TODO(lab) */
    (void)pool;
    return 0;
}

size_t pool_free_count(const pool_t *pool)
{
    /* TODO(lab) */
    (void)pool;
    return 0;
}

size_t pool_min_free(const pool_t *pool)
{
    /* TODO(lab) */
    (void)pool;
    return 0;
}

size_t pool_block_size(const pool_t *pool)
{
    /* TODO(lab) */
    (void)pool;
    return 0;
}

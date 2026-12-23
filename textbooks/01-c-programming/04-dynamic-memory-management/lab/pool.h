/**
 * @file pool.h
 * @brief Fixed-block memory pool: the interface you implement in the chapter 1.04 lab.
 *
 * A pool manages a caller-supplied buffer cut into equal-sized blocks. Because every block
 * is interchangeable, the pool cannot fragment, and allocation takes the same few
 * instructions every time. The free blocks form a singly linked list whose links are stored
 * INSIDE the free blocks themselves, so the pool needs no memory beyond the buffer and this
 * small control structure.
 *
 * The full contract is in ../lab.md. This header is complete: do not change the function
 * signatures or the status values (the tests depend on them). You may add members to
 * struct pool.
 *
 * Not thread-safe and not interrupt-safe: the caller serialises access.
 *
 * Licence: MIT (see repository LICENSE).
 */
#ifndef POOL_H
#define POOL_H

#include <stdalign.h>
#include <stddef.h>

/** Every block starts at a multiple of this, so a block can hold any object type. */
#define POOL_ALIGN ((size_t)alignof(max_align_t))

/** Result of pool_init() and pool_free(). */
enum pool_status {
    POOL_OK = 0,
    POOL_ERR_ARG = -1,        /**< NULL pointer, zero block size, or buffer too small */
    POOL_ERR_RANGE = -2,      /**< pointer is not inside this pool's block area */
    POOL_ERR_ALIGN = -3,      /**< pointer is inside the block area but not at a block start */
    POOL_ERR_DOUBLE_FREE = -4 /**< the block is already free */
};

/** Pool control block. Statically allocate one per pool; treat the members as private. */
typedef struct pool {
    unsigned char *base; /**< address of block 0 (aligned to POOL_ALIGN) */
    size_t block_size;   /**< effective size of one block in bytes */
    size_t capacity;     /**< total number of blocks */
    size_t free_count;   /**< blocks currently free */
    size_t min_free;     /**< lowest value free_count has had since pool_init() */
    void *free_head;     /**< first free block, or NULL when the pool is exhausted */
} pool_t;

/**
 * Set up @p pool to manage @p buffer_size bytes at @p buffer in blocks able to hold
 * @p block_size bytes each. The buffer is borrowed and must outlive the pool.
 *
 * @return POOL_OK, or POOL_ERR_ARG if an argument is unusable (see lab.md, R1).
 */
int pool_init(pool_t *pool, void *buffer, size_t buffer_size, size_t block_size);

/**
 * Take one block. The contents are indeterminate.
 *
 * @return the block, or NULL if the pool is exhausted (or @p pool is NULL). The caller owns
 *         the block until it passes it to pool_free() on the same pool.
 */
void *pool_alloc(pool_t *pool);

/**
 * Give a block back.
 *
 * @return POOL_OK, or a negative pool_status; on any error the pool is left unchanged.
 */
int pool_free(pool_t *pool, void *block);

/** Total number of blocks (0 for a NULL pool). */
size_t pool_capacity(const pool_t *pool);

/** Number of blocks currently free (0 for a NULL pool). */
size_t pool_free_count(const pool_t *pool);

/** Low-water mark: the smallest number of free blocks seen since pool_init(). */
size_t pool_min_free(const pool_t *pool);

/** Effective block size in bytes: what a caller may actually write into one block. */
size_t pool_block_size(const pool_t *pool);

#endif /* POOL_H */

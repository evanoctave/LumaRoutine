/**
 * @file block_pool.h
 * @brief Fixed-size block allocator for firmware (no heap). Freed blocks are filled with
 *        POOL_POISON and reused last-in first-out; freeing a block that is not allocated
 *        stops the program with a message and exit status 71.
 */
#ifndef KIT_BLOCK_POOL_H
#define KIT_BLOCK_POOL_H

#include <stddef.h>
#include <stdint.h>

#define POOL_MAX_BLOCKS 8u
#define POOL_POISON     0xA5u

typedef struct {
    unsigned char *storage;                 /**< count * block_size bytes, suitably aligned */
    size_t block_size;
    unsigned count;
    unsigned nfree;
    uint8_t free_stack[POOL_MAX_BLOCKS];
    uint8_t in_use[POOL_MAX_BLOCKS];
} block_pool_t;

void pool_init(block_pool_t *p, void *storage, size_t block_size, unsigned count);

/** @return a block with indeterminate contents, or NULL when the pool is exhausted. */
void *pool_alloc(block_pool_t *p);

void pool_free(block_pool_t *p, void *block);

/** Number of blocks currently allocated. */
unsigned pool_used(const block_pool_t *p);

#endif /* KIT_BLOCK_POOL_H */

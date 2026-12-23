/* Fixed-block allocator over caller-supplied storage. No heap, no fragmentation. */
#ifndef POOL_H
#define POOL_H

#include <stddef.h>

typedef struct pool_link {
    struct pool_link *next;
} pool_link_t;

typedef struct {
    pool_link_t *free_head;
    size_t       block_size;
    size_t       capacity;     /**< number of blocks carved out of the storage */
    size_t       in_use;
} pool_t;

/**
 * Carve storage into blocks of block_size bytes. storage must be aligned for a pointer and
 * block_size must be a multiple of the pointer size.
 * @return the number of blocks, 0 if the arguments are unusable.
 */
size_t pool_init(pool_t *p, void *storage, size_t storage_len, size_t block_size);

/** A block of block_size bytes, or NULL when the pool is exhausted. */
void *pool_alloc(pool_t *p);

/** Give a block obtained from pool_alloc back. NULL is ignored. */
void pool_free(pool_t *p, void *block);

#endif /* POOL_H */

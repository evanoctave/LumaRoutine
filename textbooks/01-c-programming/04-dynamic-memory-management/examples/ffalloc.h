/**
 * @file ffalloc.h
 * @brief A small first-fit allocator over a caller-supplied buffer (teaching code).
 *
 * This is the allocator dissected in chapter 1.04. It has the same moving parts as a
 * production general-purpose heap - block headers, an address-ordered free list, splitting,
 * coalescing - at a size that can be read in one sitting. It is NOT thread-safe and NOT
 * interrupt-safe: the caller serialises access.
 *
 * Layout of the managed region (every block size is a multiple of the platform's strictest
 * alignment, so every payload is suitably aligned for any object type):
 *
 *   | header | payload ........ | header | payload .. | header | payload ............ |
 *   ^ block 0                   ^ block 1             ^ block 2
 *
 * Licence: MIT (see repository LICENSE).
 */
#ifndef FFALLOC_H
#define FFALLOC_H

#include <stdbool.h>
#include <stddef.h>

struct ff_block; /* defined in ffalloc.c; callers never look inside a header */

/** One heap instance. Initialise with ff_init(); treat the members as private. */
typedef struct ff_heap {
    unsigned char *start;       /**< first block header (aligned) */
    unsigned char *end;         /**< one past the last managed byte */
    struct ff_block *free_list; /**< free blocks, linked in increasing address order */
} ff_heap_t;

/** Snapshot of the heap, produced by ff_get_stats(). All byte counts include headers. */
typedef struct ff_stats {
    size_t heap_bytes;   /**< bytes managed (buffer size after alignment trimming) */
    size_t used_bytes;   /**< bytes inside allocated blocks */
    size_t free_bytes;   /**< bytes inside free blocks */
    size_t largest_free; /**< largest request ff_alloc() can satisfy right now */
    size_t used_blocks;  /**< number of allocated blocks */
    size_t free_blocks;  /**< number of free blocks */
} ff_stats_t;

/** Callback for ff_walk(): called once per block in address order. */
typedef void (*ff_visit_fn)(size_t offset, size_t block_size, bool used, void *ctx);

/**
 * Start managing @p size bytes at @p buffer. The buffer is borrowed, not owned: it must
 * outlive the heap, and the caller must not touch it directly afterwards.
 *
 * @return false if the heap or buffer is NULL or the buffer cannot hold even one block.
 */
bool ff_init(ff_heap_t *heap, void *buffer, size_t size);

/**
 * Allocate @p size bytes, aligned for any object type. The memory is NOT initialised.
 *
 * @return pointer to the payload, or NULL if @p size is 0 or no free block is large enough.
 *         The caller owns the block and releases it with ff_free() on the same heap.
 */
void *ff_alloc(ff_heap_t *heap, size_t size);

/**
 * Release a block returned by ff_alloc() on the same heap. ff_free(heap, NULL) does nothing.
 *
 * @return true if the block was released (or @p ptr was NULL); false if @p ptr is rejected:
 *         outside the heap, misaligned, or naming a block that is not currently allocated
 *         (a double free). The check is a sanity check on the header, not a proof: an
 *         interior pointer whose preceding bytes happen to look like a header gets through.
 */
bool ff_free(ff_heap_t *heap, void *ptr);

/** Fill @p out with current usage figures. O(number of blocks). */
void ff_get_stats(const ff_heap_t *heap, ff_stats_t *out);

/** Visit every block, allocated and free, in address order. */
void ff_walk(const ff_heap_t *heap, ff_visit_fn visit, void *ctx);

/**
 * Verify every structural invariant: blocks tile the region exactly, sizes are aligned,
 * the free list is in address order and names exactly the free blocks, and no two free
 * blocks are adjacent. Tests call this after every operation.
 *
 * @return true if the heap is consistent.
 */
bool ff_check(const ff_heap_t *heap);

/** Bytes of bookkeeping in front of every payload (the header size, alignment-padded). */
size_t ff_header_size(void);

#endif /* FFALLOC_H */

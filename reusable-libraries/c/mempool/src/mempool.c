/**
 * @file mempool.c
 * @brief Fixed-size block allocator: implementation.
 *
 * Reading order: the three small groups of helpers (lock, free-list link, address <-> index),
 * then the optional features (bitmap, poison), then the public functions in the order of the
 * header.
 *
 * Invariants, all re-checked by eos_mempool_check():
 *   I1  the free list starting at free_head contains exactly capacity - in_use nodes;
 *   I2  every node is the start address of a block of this pool;
 *   I3  (bitmap builds) bit i is 1 exactly when block i is allocated;
 *   I4  (poison builds) every byte of a free block after its link holds the poison value.
 */
#include "eos/mempool.h"

#include <string.h>

EOS_STATIC_ASSERT(EOS_IS_POW2(EOS_MEMPOOL_ALIGN), "alignment must be a power of two");
EOS_STATIC_ASSERT(EOS_MEMPOOL_ALIGN >= alignof(unsigned char *),
                  "a block must be aligned well enough to store the free-list link");

/* ---- lock ------------------------------------------------------------------------------- */

static uintptr_t pool_lock(const eos_mempool_t *pool)
{
    return (pool->lock != NULL) ? pool->lock(pool->lock_ctx) : (uintptr_t)0u;
}

static void pool_unlock(const eos_mempool_t *pool, uintptr_t key)
{
    if (pool->unlock != NULL) {
        pool->unlock(pool->lock_ctx, key);
    }
}

/* ---- free-list link --------------------------------------------------------------------- */

/*
 * A free block stores the address of the next free block in its first sizeof(pointer) bytes.
 * That is the whole trick behind "the free list costs no memory": the bytes are unused anyway.
 *
 * The cast through void * tells the compiler the alignment is taken care of (every block starts
 * on an EOS_MEMPOOL_ALIGN boundary, checked by the static assertion above).
 *
 * Effective-type note for the careful reader: if the caller's buffer was *declared* as an array
 * of unsigned char, ISO C's aliasing rule (C11 6.5 paragraph 7) does not strictly permit reading
 * it through a pointer-typed lvalue - nor does it permit the caller to store a struct in it.
 * Every pool over static storage has this property; GCC and Clang implement it as expected, and
 * the pool's accesses to a block never overlap in time with the caller's (the pool only touches
 * free blocks). An exactly conforming version would use memcpy for the two accesses below, which
 * -ffreestanding turns into two real function calls on the hot path.
 */
static unsigned char *link_load(const unsigned char *block)
{
    return *(unsigned char *const *)(const void *)block;
}

static void link_store(unsigned char *block, unsigned char *next)
{
    *(unsigned char **)(void *)block = next;
}

/* ---- address <-> block index ------------------------------------------------------------ */

/*
 * Classify an arbitrary pointer. The comparison is done on integers because comparing pointers
 * into different objects with < is undefined behaviour in C; converting to uintptr_t first is
 * well defined and, on every flat-address machine, gives the answer we want.
 */
static eos_status_t block_index(const eos_mempool_t *pool, const void *ptr, size_t *index)
{
    uintptr_t addr = (uintptr_t)ptr;
    uintptr_t first = (uintptr_t)pool->blocks;
    size_t span = pool->stats.capacity * pool->block_size;

    if ((addr < first) || ((addr - first) >= span)) {
        return EOS_ERR_RANGE;
    }
    size_t offset = (size_t)(addr - first);
    if ((offset % pool->block_size) != 0u) {
        return EOS_ERR_NOT_FOUND;
    }
    *index = offset / pool->block_size;
    return EOS_OK;
}

static void saturating_increment(uint32_t *counter)
{
    if (*counter != UINT32_MAX) {
        (*counter)++;
    }
}

/* ---- optional feature: allocated/free bitmap -------------------------------------------- */

#if EOS_MEMPOOL_DOUBLE_FREE_CHECK

/* The (unsigned) casts keep the arithmetic unsigned: an unsigned char operand would otherwise be
 * promoted to (signed) int before shifting and masking. */
static bool bitmap_is_allocated(const eos_mempool_t *pool, size_t index)
{
    return (((unsigned)pool->bitmap[index / 8u] >> (index % 8u)) & 1u) != 0u;
}

static void bitmap_mark_allocated(eos_mempool_t *pool, size_t index)
{
    pool->bitmap[index / 8u] |= (unsigned char)(1u << (index % 8u));
}

static void bitmap_mark_free(eos_mempool_t *pool, size_t index)
{
    pool->bitmap[index / 8u] &= (unsigned char)~(1u << (index % 8u));
}

static size_t bitmap_count_allocated(const eos_mempool_t *pool)
{
    size_t count = 0u;
    for (size_t i = 0u; i < pool->stats.capacity; i++) {
        if (bitmap_is_allocated(pool, i)) {
            count++;
        }
    }
    return count;
}

#endif /* EOS_MEMPOOL_DOUBLE_FREE_CHECK */

/* ---- optional feature: poison ----------------------------------------------------------- */

#if EOS_MEMPOOL_POISON

/* The link occupies the first bytes of a free block, so the poison starts right after it. */
static void poison_fill(const eos_mempool_t *pool, unsigned char *block)
{
    memset(block + sizeof(unsigned char *), (int)EOS_MEMPOOL_POISON_BYTE,
           pool->block_size - sizeof(unsigned char *));
}

static bool poison_is_intact(const eos_mempool_t *pool, const unsigned char *block)
{
    for (size_t i = sizeof(unsigned char *); i < pool->block_size; i++) {
        if (block[i] != (unsigned char)EOS_MEMPOOL_POISON_BYTE) {
            return false;
        }
    }
    return true;
}

/*
 * A write through a stale pointer most often hits the *start* of the object - exactly where a
 * free block keeps its link. Following a damaged link would hand out a wild pointer, so the
 * link is validated as well: it must be NULL or the address of another free block.
 */
static bool link_is_valid(const eos_mempool_t *pool, const unsigned char *next)
{
    size_t index = 0u;

    if (next == NULL) {
        return true;
    }
    if (block_index(pool, next, &index) != EOS_OK) {
        return false;
    }
#if EOS_MEMPOOL_DOUBLE_FREE_CHECK
    if (bitmap_is_allocated(pool, index)) {
        return false;
    }
#endif
    return true;
}

static bool free_block_is_intact(const eos_mempool_t *pool, const unsigned char *block)
{
    return poison_is_intact(pool, block) && link_is_valid(pool, link_load(block));
}

#endif /* EOS_MEMPOOL_POISON */

/* ---- init ------------------------------------------------------------------------------- */

/* Bytes to skip so that the first block starts on an EOS_MEMPOOL_ALIGN boundary. */
static size_t alignment_padding(const void *buffer)
{
    size_t misalignment = (size_t)((uintptr_t)buffer % EOS_MEMPOOL_ALIGN);
    return (misalignment == 0u) ? 0u : (EOS_MEMPOOL_ALIGN - misalignment);
}

/*
 * Largest number of blocks that fit in `usable` bytes.
 *
 * With the bitmap, n blocks cost n * block_size + ceil(n / 8) bytes. Think of it in groups:
 * eight blocks plus their one bitmap byte cost 8 * block_size + 1 bytes. Take as many full
 * groups as fit; whatever remains can hold one more bitmap byte and up to seven more blocks.
 * (8 * block_size cannot overflow: init rejects block sizes above EOS_MEMPOOL_MAX_BLOCK_SIZE.)
 */
static size_t max_blocks(size_t usable, size_t block_size)
{
#if EOS_MEMPOOL_DOUBLE_FREE_CHECK
    size_t group_cost = (8u * block_size) + 1u;
    size_t groups = usable / group_cost;
    size_t remainder = usable % group_cost;
    size_t extra = (remainder > 0u) ? ((remainder - 1u) / block_size) : 0u;
    return (groups * 8u) + extra;
#else
    return usable / block_size;
#endif
}

/*
 * Thread the free list through the blocks. Built back to front so that the list starts at
 * block 0 and the first allocations come out in ascending address order - not required for
 * correctness, but it makes memory dumps and tests easy to read.
 */
static void build_free_list(eos_mempool_t *pool)
{
    pool->free_head = NULL;
    for (size_t i = pool->stats.capacity; i-- > 0u;) {
        unsigned char *block = pool->blocks + (i * pool->block_size);
#if EOS_MEMPOOL_POISON
        poison_fill(pool, block);
#endif
        link_store(block, pool->free_head);
        pool->free_head = block;
    }
}

eos_status_t eos_mempool_init(eos_mempool_t *pool, void *buffer, size_t buffer_size,
                              size_t block_size)
{
    if ((pool == NULL) || (buffer == NULL) || (buffer_size == 0u) || (block_size == 0u)) {
        return EOS_ERR_ARG;
    }
    if (block_size > EOS_MEMPOOL_MAX_BLOCK_SIZE) {
        return EOS_ERR_OVERFLOW;
    }

    size_t padding = alignment_padding(buffer);
    if (padding >= buffer_size) {
        return EOS_ERR_NOMEM;
    }
    size_t rounded = EOS_MEMPOOL_BLOCK_SIZE(block_size);
    size_t capacity = max_blocks(buffer_size - padding, rounded);
    if (capacity == 0u) {
        return EOS_ERR_NOMEM;
    }

    *pool = (eos_mempool_t){0}; /* counters 0, lock removed, pointers NULL */
    pool->blocks = (unsigned char *)buffer + padding;
    pool->block_size = rounded;
    pool->stats.capacity = capacity;
#if EOS_MEMPOOL_DOUBLE_FREE_CHECK
    pool->bitmap = pool->blocks + (capacity * rounded);
    memset(pool->bitmap, 0, EOS_MEMPOOL_BITMAP_BYTES(capacity));
#endif
    build_free_list(pool);
    return EOS_OK;
}

eos_status_t eos_mempool_set_lock(eos_mempool_t *pool, eos_mempool_lock_fn lock,
                                  eos_mempool_unlock_fn unlock, void *ctx)
{
    if ((pool == NULL) || ((lock == NULL) != (unlock == NULL))) {
        return EOS_ERR_ARG;
    }
    pool->lock = lock;
    pool->unlock = unlock;
    pool->lock_ctx = ctx;
    return EOS_OK;
}

/* ---- alloc ------------------------------------------------------------------------------ */

/* Pop the head of the free list. Caller holds the lock. */
static unsigned char *take_block(eos_mempool_t *pool)
{
    unsigned char *block = pool->free_head;

    if (block == NULL) {
        saturating_increment(&pool->stats.alloc_failures);
        return NULL;
    }
#if EOS_MEMPOOL_POISON
    if (!free_block_is_intact(pool, block)) {
        /* Someone wrote to this block after freeing it. Its contents and its link cannot be
         * trusted, so it is neither handed out nor skipped: the pool refuses, loudly. */
        saturating_increment(&pool->stats.corruptions);
        return NULL;
    }
#endif
    pool->free_head = link_load(block);
#if EOS_MEMPOOL_DOUBLE_FREE_CHECK
    bitmap_mark_allocated(pool, (size_t)(block - pool->blocks) / pool->block_size);
#endif
    pool->stats.in_use++;
    if (pool->stats.in_use > pool->stats.high_water) {
        pool->stats.high_water = pool->stats.in_use;
    }
    return block;
}

void *eos_mempool_alloc(eos_mempool_t *pool)
{
    if (pool == NULL) {
        return NULL;
    }
    uintptr_t key = pool_lock(pool);
    unsigned char *block = take_block(pool);
    pool_unlock(pool, key);
    return block;
}

/* ---- free ------------------------------------------------------------------------------- */

/* Validate, then push onto the free list. Caller holds the lock. */
static eos_status_t return_block(eos_mempool_t *pool, void *ptr)
{
    size_t index = 0u;

    if (ptr == NULL) {
        return EOS_ERR_ARG;
    }
    eos_status_t st = block_index(pool, ptr, &index);
    if (st != EOS_OK) {
        return st;
    }
    /* Works without the bitmap too: with nothing allocated, any free is one too many. */
    if (pool->stats.in_use == 0u) {
        return EOS_ERR_STATE;
    }
#if EOS_MEMPOOL_DOUBLE_FREE_CHECK
    if (!bitmap_is_allocated(pool, index)) {
        return EOS_ERR_STATE;
    }
    bitmap_mark_free(pool, index);
#endif

    unsigned char *block = (unsigned char *)ptr;
#if EOS_MEMPOOL_POISON
    poison_fill(pool, block);
#endif
    link_store(block, pool->free_head);
    pool->free_head = block;
    pool->stats.in_use--;
    return EOS_OK;
}

eos_status_t eos_mempool_free(eos_mempool_t *pool, void *block)
{
    if (pool == NULL) {
        return EOS_ERR_ARG;
    }
    uintptr_t key = pool_lock(pool);
    eos_status_t st = return_block(pool, block);
    if (st != EOS_OK) {
        saturating_increment(&pool->stats.free_errors);
    }
    pool_unlock(pool, key);
    return st;
}

/* ---- queries ---------------------------------------------------------------------------- */

bool eos_mempool_owns(const eos_mempool_t *pool, const void *ptr)
{
    size_t index = 0u;

    if ((pool == NULL) || (ptr == NULL)) {
        return false;
    }
    return block_index(pool, ptr, &index) == EOS_OK;
}

size_t eos_mempool_block_size(const eos_mempool_t *pool)
{
    return (pool != NULL) ? pool->block_size : 0u;
}

size_t eos_mempool_capacity(const eos_mempool_t *pool)
{
    return (pool != NULL) ? pool->stats.capacity : 0u;
}

eos_status_t eos_mempool_get_stats(eos_mempool_t *pool, eos_mempool_stats_t *out)
{
    if ((pool == NULL) || (out == NULL)) {
        return EOS_ERR_ARG;
    }
    uintptr_t key = pool_lock(pool);
    *out = pool->stats;
    pool_unlock(pool, key);
    return EOS_OK;
}

eos_status_t eos_mempool_reset_stats(eos_mempool_t *pool)
{
    if (pool == NULL) {
        return EOS_ERR_ARG;
    }
    uintptr_t key = pool_lock(pool);
    pool->stats.high_water = pool->stats.in_use;
    pool->stats.alloc_failures = 0u;
    pool->stats.free_errors = 0u;
    pool->stats.corruptions = 0u;
    pool_unlock(pool, key);
    return EOS_OK;
}

/* ---- consistency check ------------------------------------------------------------------ */

/* Invariants I1..I4 from the top of this file. Caller holds the lock. */
static eos_status_t check_invariants(const eos_mempool_t *pool)
{
    if (pool->stats.in_use > pool->stats.capacity) {
        return EOS_ERR_INTERNAL;
    }
    size_t expected_free = pool->stats.capacity - pool->stats.in_use;
    size_t seen = 0u;

    for (const unsigned char *block = pool->free_head; block != NULL; block = link_load(block)) {
        size_t index = 0u;

        /* Counting first bounds the walk: a corrupted list that loops cannot hang us. */
        if (seen == expected_free) {
            return EOS_ERR_INTERNAL;
        }
        if (block_index(pool, block, &index) != EOS_OK) {
            return EOS_ERR_INTERNAL;
        }
#if EOS_MEMPOOL_DOUBLE_FREE_CHECK
        if (bitmap_is_allocated(pool, index)) {
            return EOS_ERR_INTERNAL;
        }
#endif
#if EOS_MEMPOOL_POISON
        if (!poison_is_intact(pool, block)) {
            return EOS_ERR_INTERNAL;
        }
#endif
        seen++;
    }
    if (seen != expected_free) {
        return EOS_ERR_INTERNAL;
    }
#if EOS_MEMPOOL_DOUBLE_FREE_CHECK
    if (bitmap_count_allocated(pool) != pool->stats.in_use) {
        return EOS_ERR_INTERNAL;
    }
#endif
    return EOS_OK;
}

eos_status_t eos_mempool_check(eos_mempool_t *pool)
{
    if (pool == NULL) {
        return EOS_ERR_ARG;
    }
    uintptr_t key = pool_lock(pool);
    eos_status_t st = check_invariants(pool);
    pool_unlock(pool, key);
    return st;
}

unsigned eos_mempool_features(void)
{
    unsigned features = 0u;
#if EOS_MEMPOOL_DOUBLE_FREE_CHECK
    features |= EOS_MEMPOOL_FEATURE_DOUBLE_FREE_CHECK;
#endif
#if EOS_MEMPOOL_POISON
    features |= EOS_MEMPOOL_FEATURE_POISON;
#endif
    return features;
}

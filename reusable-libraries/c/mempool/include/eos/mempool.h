/**
 * @file mempool.h
 * @brief Fixed-size block allocator over a caller-supplied buffer.
 *
 * A pool cuts one buffer into `capacity` blocks of identical size and hands them out one at a
 * time. Allocation and release are O(1): the free blocks form a singly linked list whose links
 * are stored *inside* the free blocks themselves, so the list costs no extra memory.
 *
 * @code
 *     static alignas(max_align_t) unsigned char storage[EOS_MEMPOOL_BUFFER_SIZE(sizeof(msg_t), 16)];
 *     static eos_mempool_t pool;
 *
 *     eos_mempool_init(&pool, storage, sizeof storage, sizeof(msg_t));   // 16 blocks
 *     msg_t *m = eos_mempool_alloc(&pool);                               // NULL when exhausted
 *     ...
 *     eos_mempool_free(&pool, m);                                        // validated, see below
 * @endcode
 *
 * Buffer layout after eos_mempool_init():
 *
 * @verbatim
 *   buffer                                                            buffer + buffer_size
 *   | pad | block 0 | block 1 | ... | block N-1 | state bitmap | unused tail |
 *         ^ aligned to EOS_MEMPOOL_ALIGN         ^ 1 bit per block (optional)
 * @endverbatim
 *
 * Compile-time options. They change the code in src/mempool.c and the sizing macros below, never
 * the layout of ::eos_mempool_t. Define them on the compiler command line for the library *and*
 * its users (in CMake: `target_compile_definitions(eos_mempool PUBLIC ...)`), not in one source
 * file. eos_mempool_features() reports what the linked library was really built with.
 *
 * | Macro                           | Default | Effect                                              |
 * |---------------------------------|---------|-----------------------------------------------------|
 * | `EOS_MEMPOOL_DOUBLE_FREE_CHECK` | 1       | one state bit per block; free() rejects a block that is not currently allocated |
 * | `EOS_MEMPOOL_POISON`            | 0       | freed blocks are filled with a pattern that alloc() verifies (use-after-free detector) |
 * | `EOS_MEMPOOL_POISON_BYTE`       | 0xDD    | the fill pattern                                    |
 *
 * Needs only `<stddef.h>`, `<stdint.h>`, `<stdbool.h>`, `<stdalign.h>` and `memset` from
 * `<string.h>`; no dynamic allocation, no I/O. Thread and interrupt safety are opt-in through
 * eos_mempool_set_lock().
 */
#ifndef EOS_MEMPOOL_H
#define EOS_MEMPOOL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifndef __cplusplus
#include <stdalign.h> /* alignof: a keyword in C++, a macro from this header in C11 */
#endif

#include "eos/compiler.h"
#include "eos/status.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---- compile-time configuration -------------------------------------------------------- */

/** 1: keep one allocated/free bit per block and reject double frees. 0: no bitmap, no check. */
#ifndef EOS_MEMPOOL_DOUBLE_FREE_CHECK
#define EOS_MEMPOOL_DOUBLE_FREE_CHECK 1
#endif

/** 1: fill freed blocks with ::EOS_MEMPOOL_POISON_BYTE and verify the fill on allocation. */
#ifndef EOS_MEMPOOL_POISON
#define EOS_MEMPOOL_POISON 0
#endif

/** Byte written over a freed block when poisoning is enabled. 0xDD reads as "dead" in a dump. */
#ifndef EOS_MEMPOOL_POISON_BYTE
#define EOS_MEMPOOL_POISON_BYTE 0xDDu
#endif

/* ---- sizing helpers (usable in constant expressions) ------------------------------------ */

/**
 * Alignment of every block: the strictest fundamental alignment of the target
 * (`alignof(max_align_t)`: 16 on x86-64 and AArch64, 8 on 32-bit Arm). A block can therefore
 * hold any standard object type that fits in it, exactly like memory from `malloc`.
 */
#define EOS_MEMPOOL_ALIGN (alignof(max_align_t))

/**
 * Real block size for a requested size: at least one pointer (a free block stores the free-list
 * link in its first bytes), rounded up to a multiple of ::EOS_MEMPOOL_ALIGN so that every block
 * starts on an aligned address. Example on Cortex-M4 (pointer 4, alignment 8): 1..8 -> 8,
 * 9..16 -> 16, 20 -> 24. On x86-64 (pointer 8, alignment 16): 1..16 -> 16, 20 -> 32.
 */
#define EOS_MEMPOOL_BLOCK_SIZE(size) \
    EOS_ALIGN_UP(EOS_MAX((size_t)(size), sizeof(void *)), EOS_MEMPOOL_ALIGN)

/** Bytes of state bitmap needed for `count` blocks (0 when the double-free check is off). */
#if EOS_MEMPOOL_DOUBLE_FREE_CHECK
#define EOS_MEMPOOL_BITMAP_BYTES(count) (((size_t)(count) + 7u) / 8u)
#else
#define EOS_MEMPOOL_BITMAP_BYTES(count) ((size_t)0u)
#endif

/**
 * Buffer size that yields exactly `count` blocks able to hold objects of `size` bytes, provided
 * the buffer itself is aligned to ::EOS_MEMPOOL_ALIGN (declare it with
 * `alignas(max_align_t)`). An unaligned buffer loses up to `EOS_MEMPOOL_ALIGN - 1` bytes to
 * padding and may end up one block short: always read the truth from eos_mempool_capacity().
 */
#define EOS_MEMPOOL_BUFFER_SIZE(size, count) \
    ((size_t)(count) * EOS_MEMPOOL_BLOCK_SIZE(size) + EOS_MEMPOOL_BITMAP_BYTES(count))

/** Largest `block_size` eos_mempool_init() accepts; larger values could overflow its arithmetic. */
#define EOS_MEMPOOL_MAX_BLOCK_SIZE (SIZE_MAX / 16u)

/* ---- types ------------------------------------------------------------------------------ */

/**
 * Enter a critical section that protects one pool.
 * @param ctx the pointer given to eos_mempool_set_lock().
 * @return a value handed back to the matching unlock call. An interrupt-masking lock returns the
 *         previous interrupt state here so that unlock can *restore* it instead of blindly
 *         enabling interrupts; a mutex lock simply returns 0.
 */
typedef uintptr_t (*eos_mempool_lock_fn)(void *ctx);

/**
 * Leave the critical section entered by the matching ::eos_mempool_lock_fn.
 * @param ctx the pointer given to eos_mempool_set_lock().
 * @param key the value the lock call returned.
 */
typedef void (*eos_mempool_unlock_fn)(void *ctx, uintptr_t key);

/** Usage counters of one pool; a consistent snapshot is returned by eos_mempool_get_stats(). */
typedef struct eos_mempool_stats {
    size_t capacity;         /**< total number of blocks */
    size_t in_use;           /**< blocks currently allocated */
    size_t high_water;       /**< largest value `in_use` has reached (since init or reset) */
    uint32_t alloc_failures; /**< allocations refused because the pool was empty; saturates */
    uint32_t free_errors;    /**< frees rejected (NULL, foreign pointer, double free); saturates */
    uint32_t corruptions;    /**< allocations refused because a free block was damaged
                                  (only counted when poisoning is enabled); saturates */
} eos_mempool_stats_t;

/**
 * A pool. Caller-owned; treat the members as private and use the functions below. The struct
 * holds no pointer to itself, so it may live in static storage, on a stack or inside another
 * object, but it must not be copied while blocks are outstanding.
 */
typedef struct eos_mempool {
    unsigned char *blocks;        /**< address of block 0 (aligned) */
    unsigned char *bitmap;        /**< one bit per block, 1 = allocated; NULL when not built in */
    unsigned char *free_head;     /**< first free block, NULL when the pool is exhausted */
    size_t block_size;            /**< rounded block size in bytes */
    eos_mempool_stats_t stats;    /**< counters, guarded by the lock */
    eos_mempool_lock_fn lock;     /**< NULL = no locking */
    eos_mempool_unlock_fn unlock; /**< NULL exactly when `lock` is NULL */
    void *lock_ctx;               /**< passed to lock and unlock */
} eos_mempool_t;

/** Bit in eos_mempool_features(): the double-free bitmap is compiled in. */
#define EOS_MEMPOOL_FEATURE_DOUBLE_FREE_CHECK 0x01u
/** Bit in eos_mempool_features(): poisoning of freed blocks is compiled in. */
#define EOS_MEMPOOL_FEATURE_POISON 0x02u

/* ---- functions -------------------------------------------------------------------------- */

/**
 * @brief Build a pool inside `buffer`.
 *
 * The first block is placed at the first address in the buffer that is a multiple of
 * ::EOS_MEMPOOL_ALIGN; `block_size` is rounded as described at ::EOS_MEMPOOL_BLOCK_SIZE; as many
 * blocks as fit are created (each group of eight blocks also needs one bitmap byte when the
 * double-free check is compiled in). Any lock installed earlier is removed.
 *
 * @param pool        pool object to initialize.
 * @param buffer      storage for the blocks; must outlive the pool. Any alignment is accepted.
 * @param buffer_size size of `buffer` in bytes.
 * @param block_size  size of the largest object a block must hold, in bytes (> 0).
 * @retval EOS_OK           the pool has at least one block.
 * @retval EOS_ERR_ARG      `pool` or `buffer` is NULL, or `buffer_size` or `block_size` is 0.
 * @retval EOS_ERR_OVERFLOW `block_size` exceeds ::EOS_MEMPOOL_MAX_BLOCK_SIZE.
 * @retval EOS_ERR_NOMEM    the buffer is too small for a single block (after alignment).
 *
 * Complexity O(capacity) (O(buffer_size) with poisoning). Does not block. Not thread-safe: call
 * it before the pool is shared. On failure `*pool` is left untouched.
 */
EOS_NODISCARD eos_status_t eos_mempool_init(eos_mempool_t *pool, void *buffer, size_t buffer_size,
                                            size_t block_size);

/**
 * @brief Install (or remove) the critical-section callbacks used by every later operation.
 *
 * Without a lock the pool may be used from one execution context only. With a lock, alloc, free,
 * get_stats, reset_stats and check each run inside one lock/unlock pair, so they may be called
 * from any context the lock protects against (threads for a mutex; threads and interrupt
 * handlers for an interrupt-masking lock).
 *
 * @param pool   an initialized pool.
 * @param lock   called before the pool's state is touched; NULL removes the lock.
 * @param unlock called afterwards with the value `lock` returned; NULL exactly when `lock` is.
 * @param ctx    passed unchanged to both callbacks (for example a mutex pointer); may be NULL.
 * @retval EOS_OK      callbacks stored.
 * @retval EOS_ERR_ARG `pool` is NULL, or only one of `lock` / `unlock` is NULL.
 *
 * O(1). Not thread-safe itself: call it right after eos_mempool_init(), before sharing the pool.
 */
EOS_NODISCARD eos_status_t eos_mempool_set_lock(eos_mempool_t *pool, eos_mempool_lock_fn lock,
                                                eos_mempool_unlock_fn unlock, void *ctx);

/**
 * @brief Take one block from the pool.
 *
 * The block's contents are indeterminate (with poisoning enabled: the poison pattern after the
 * first `sizeof(void *)` bytes). It is aligned to ::EOS_MEMPOOL_ALIGN and
 * eos_mempool_block_size() bytes long.
 *
 * @return a block, or NULL when `pool` is NULL, when no block is free (counted in
 *         `alloc_failures`), or - with poisoning enabled - when the next free block was modified
 *         after it was freed (counted in `corruptions`; the damaged block stays where it is and
 *         the pool keeps refusing until the fault is dealt with).
 *
 * O(1); with poisoning O(block_size) because the fill is verified. Never blocks. Safe from an
 * interrupt handler when an interrupt-masking lock is installed (or the pool is used from that
 * handler only).
 */
EOS_NODISCARD void *eos_mempool_alloc(eos_mempool_t *pool);

/**
 * @brief Give a block back to its pool.
 *
 * The pointer is validated before anything is written, so a bad call cannot damage the pool.
 * Every rejected call (except `pool == NULL`) is counted in `free_errors`.
 *
 * @param pool  the pool the block came from.
 * @param block a pointer previously returned by eos_mempool_alloc() on this pool.
 * @retval EOS_OK            block returned to the pool.
 * @retval EOS_ERR_ARG       `pool` or `block` is NULL. (Unlike `free(NULL)` this is reported:
 *                           in firmware a NULL free usually means a lost pointer.)
 * @retval EOS_ERR_RANGE     `block` does not point into this pool's block area.
 * @retval EOS_ERR_NOT_FOUND `block` points into the pool but not at the start of a block.
 * @retval EOS_ERR_STATE     the block is not currently allocated: a double free, or a free of a
 *                           block that was never handed out. Detected exactly with the
 *                           double-free check compiled in; without it only when the pool has no
 *                           allocated block at all.
 *
 * O(1); with poisoning O(block_size) for the fill. Never blocks. Interrupt safety as for
 * eos_mempool_alloc().
 */
EOS_NODISCARD eos_status_t eos_mempool_free(eos_mempool_t *pool, void *block);

/**
 * @brief Whether `ptr` is the start address of one of this pool's blocks (allocated or free).
 * @return false for NULL arguments, addresses outside the pool and interior addresses.
 *
 * O(1), reads only fields that never change after init: callable from any context without the
 * lock.
 */
bool eos_mempool_owns(const eos_mempool_t *pool, const void *ptr);

/** @brief Rounded size of each block in bytes; 0 if `pool` is NULL. O(1), any context. */
size_t eos_mempool_block_size(const eos_mempool_t *pool);

/** @brief Total number of blocks; 0 if `pool` is NULL. O(1), any context. */
size_t eos_mempool_capacity(const eos_mempool_t *pool);

/**
 * @brief Copy the usage counters, taken inside the pool's lock so that they are consistent.
 * @retval EOS_OK      `*out` filled in.
 * @retval EOS_ERR_ARG `pool` or `out` is NULL.
 *
 * O(1). Never blocks. Interrupt safety as for eos_mempool_alloc().
 */
EOS_NODISCARD eos_status_t eos_mempool_get_stats(eos_mempool_t *pool, eos_mempool_stats_t *out);

/**
 * @brief Start a new measurement period: `high_water` becomes the current `in_use` and the three
 *        error counters become 0. `capacity` and `in_use` are not affected.
 * @retval EOS_OK      counters reset.
 * @retval EOS_ERR_ARG `pool` is NULL.
 *
 * O(1). Never blocks. Interrupt safety as for eos_mempool_alloc().
 */
EOS_NODISCARD eos_status_t eos_mempool_reset_stats(eos_mempool_t *pool);

/**
 * @brief Walk the whole free list and verify every invariant the pool relies on.
 *
 * Checks that the free list has exactly `capacity - in_use` nodes, that each node is a real
 * block address, that (bitmap builds) no node is marked allocated and the number of allocated
 * bits equals `in_use`, and that (poison builds) no free block was modified.
 *
 * @retval EOS_OK           the pool is consistent.
 * @retval EOS_ERR_ARG      `pool` is NULL.
 * @retval EOS_ERR_INTERNAL an invariant is violated: memory corruption or a use-after-free.
 *
 * O(capacity) (O(buffer size) with poisoning), all of it inside the lock: a debugging and
 * self-test aid, not something to call from an interrupt handler or a hot path.
 */
EOS_NODISCARD eos_status_t eos_mempool_check(eos_mempool_t *pool);

/**
 * @brief Which optional features the linked library was compiled with.
 * @return bitwise OR of `EOS_MEMPOOL_FEATURE_*`.
 *
 * Compare with the macros the application was compiled with to catch a configuration mismatch
 * between the library and its users at start-up.
 */
unsigned eos_mempool_features(void);

#ifdef __cplusplus
}
#endif

#endif /* EOS_MEMPOOL_H */

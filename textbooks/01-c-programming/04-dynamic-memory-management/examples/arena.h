/**
 * @file arena.h
 * @brief Bump ("arena") allocator with stack-like mark/release, over a caller-supplied buffer.
 *
 * Allocation is one addition and one comparison. There is no per-object free: memory is
 * reclaimed by releasing back to a mark, or by resetting the whole arena. That restriction is
 * the point - with no holes there is nothing to fragment and nothing to search.
 * Not thread-safe; the caller serialises access.
 *
 * Licence: MIT (see repository LICENSE).
 */
#ifndef ARENA_H
#define ARENA_H

#include <stddef.h>

/** An arena. Initialise with arena_init(); treat the members as private. */
typedef struct arena {
    unsigned char *base; /**< start of the borrowed buffer */
    size_t capacity;     /**< size of the buffer in bytes */
    size_t used;         /**< offset of the next free byte */
    size_t peak;         /**< highest value `used` has reached (for sizing the buffer) */
} arena_t;

/** A saved position, returned by arena_mark() and consumed by arena_release(). */
typedef size_t arena_mark_t;

/** Start an arena over @p buffer (borrowed: it must outlive the arena). */
void arena_init(arena_t *arena, void *buffer, size_t capacity);

/**
 * Allocate @p size bytes aligned to @p align (a power of two). Memory is NOT initialised.
 *
 * @return the block, or NULL if @p size is 0, @p align is not a power of two, or the arena
 *         does not have room. The arena owns the block; there is no matching free.
 */
void *arena_alloc(arena_t *arena, size_t size, size_t align);

/** Remember the current position. */
arena_mark_t arena_mark(const arena_t *arena);

/** Discard everything allocated since @p mark. Marks are released in LIFO order; a mark
 *  beyond the current position is ignored. Pointers into the released part become dangling. */
void arena_release(arena_t *arena, arena_mark_t mark);

/** Discard everything: equivalent to releasing to a mark taken right after arena_init(). */
void arena_reset(arena_t *arena);

/** Bytes still available, ignoring alignment padding of the next request. */
size_t arena_remaining(const arena_t *arena);

/** Typed convenience: `struct node *n = ARENA_NEW(&a, struct node);` */
#define ARENA_NEW(arena, type) ((type *)arena_alloc((arena), sizeof(type), _Alignof(type)))

#endif /* ARENA_H */

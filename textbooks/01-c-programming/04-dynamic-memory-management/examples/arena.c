/**
 * @file arena.c
 * @brief Bump allocator implementation: see arena.h.
 */
#include "arena.h"

#include <stdint.h>

void arena_init(arena_t *arena, void *buffer, size_t capacity)
{
    arena->base = buffer;
    arena->capacity = (buffer != NULL) ? capacity : 0u;
    arena->used = 0u;
    arena->peak = 0u;
}

void *arena_alloc(arena_t *arena, size_t size, size_t align)
{
    /* A power of two has exactly one bit set, so x & (x - 1) clears it to zero. */
    if (size == 0u || align == 0u || (align & (align - 1u)) != 0u) {
        return NULL;
    }
    /* Align the ADDRESS, not the offset: the buffer itself may start anywhere. */
    uintptr_t next = (uintptr_t)arena->base + arena->used;
    size_t pad = (size_t)((align - (next & (align - 1u))) & (align - 1u));

    /* Written as subtractions so that a huge `size` cannot wrap the comparison. */
    size_t room = arena->capacity - arena->used;
    if (pad > room || size > room - pad) {
        return NULL;
    }
    unsigned char *p = arena->base + arena->used + pad;
    arena->used += pad + size;
    if (arena->used > arena->peak) {
        arena->peak = arena->used;
    }
    return p;
}

arena_mark_t arena_mark(const arena_t *arena)
{
    return arena->used;
}

void arena_release(arena_t *arena, arena_mark_t mark)
{
    if (mark <= arena->used) {
        arena->used = mark;
    }
}

void arena_reset(arena_t *arena)
{
    arena->used = 0u;
}

size_t arena_remaining(const arena_t *arena)
{
    return arena->capacity - arena->used;
}

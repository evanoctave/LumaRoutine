#include "arena.h"

#include <string.h>

static size_t round_up(size_t n)
{
    return (n + (ARENA_ALIGN - 1u)) & ~(size_t)(ARENA_ALIGN - 1u);
}

void arena_init(arena_t *a, void *buf, size_t cap)
{
    a->base = buf;
    a->cap = cap & ~(size_t)(ARENA_ALIGN - 1u);
    a->used = 0;
}

void *arena_alloc(arena_t *a, size_t n)
{
    if (n == 0u) {
        n = 1u;
    }
    size_t size = round_up(n);
    if (size < n || size > a->cap - a->used) {   /* size < n: n was within ARENA_ALIGN of SIZE_MAX */
        return NULL;
    }
    void *block = a->base + a->used;
    a->used += size;
    return block;
}

char *arena_strndup(arena_t *a, const char *s, size_t len)
{
    char *copy = arena_alloc(a, len + 1u);
    if (copy == NULL) {
        return NULL;
    }
    memcpy(copy, s, len);
    copy[len] = '\0';
    return copy;
}

size_t arena_remaining(const arena_t *a)
{
    return a->cap - a->used;
}

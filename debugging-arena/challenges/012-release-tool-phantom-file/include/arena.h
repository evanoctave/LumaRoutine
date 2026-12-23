/* arena - bump allocator over a caller-supplied buffer.
 *
 * relman is a run-once command-line tool: everything it allocates lives until the process
 * exits. An arena makes that explicit - allocation is a pointer increment, there is no free(),
 * and the whole lot disappears with the buffer.
 */
#ifndef RELMAN_ARENA_H
#define RELMAN_ARENA_H

#include <stddef.h>

#define ARENA_ALIGN 8u   /**< every block starts on a multiple of this and occupies a multiple of it */

typedef struct {
    unsigned char *base;
    size_t         cap;    /**< usable bytes, a multiple of ARENA_ALIGN */
    size_t         used;   /**< bytes handed out so far, a multiple of ARENA_ALIGN */
} arena_t;

/**
 * Start using buf[0 .. cap-1] as an arena. buf must be aligned to ARENA_ALIGN; a cap that is not
 * a multiple of ARENA_ALIGN is rounded down. The buffer is not cleared.
 */
void arena_init(arena_t *a, void *buf, size_t cap);

/**
 * Hand out a block of at least n bytes (n == 0 is treated as 1). The block occupies n rounded
 * up to a multiple of ARENA_ALIGN.
 * @return the block, or NULL when fewer than that many bytes are left (the arena is unchanged).
 */
void *arena_alloc(arena_t *a, size_t n);

/** Copy the first len characters of s into the arena and terminate the copy. NULL if full. */
char *arena_strndup(arena_t *a, const char *s, size_t len);

/** Bytes still available. */
size_t arena_remaining(const arena_t *a);

#endif /* RELMAN_ARENA_H */

/* path - the one path operation relman needs. */
#ifndef RELMAN_PATH_H
#define RELMAN_PATH_H

#include <stddef.h>

#include "arena.h"

/**
 * Build "<dir>/<rel>" as a new NUL-terminated string in the arena.
 *
 * - Trailing slashes of dir are dropped first ("out//" behaves like "out"); a dir of "/" stays "/".
 * - Leading "./" components of rel are dropped ("./app/a.bin" behaves like "app/a.bin").
 * - rel is given as pointer + length and need not be terminated.
 *
 * The result occupies exactly strlen(result) + 1 bytes of the arena before rounding.
 *
 * @return the new string, or NULL if it does not fit into the arena (the arena is unchanged).
 */
char *path_join(arena_t *a, const char *dir, const char *rel, size_t rel_len);

#endif /* RELMAN_PATH_H */

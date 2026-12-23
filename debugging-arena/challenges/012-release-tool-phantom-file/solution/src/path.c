#include "path.h"

#include <string.h>

char *path_join(arena_t *a, const char *dir, const char *rel, size_t rel_len)
{
    size_t dir_len = strlen(dir);

    /* "out/" and "out" name the same directory; keep a lone "/" */
    while (dir_len > 1u && dir[dir_len - 1u] == '/') {
        dir_len--;
    }
    /* "./file" is "file" */
    while (rel_len >= 2u && rel[0] == '.' && rel[1] == '/') {
        rel += 2;
        rel_len -= 2u;
    }

    int    need_sep = !(dir_len == 1u && dir[0] == '/');
    size_t total = dir_len + (need_sep ? 1u : 0u) + rel_len;   /* <dir> '/' <rel> */

    /* total counts characters; a C string of total characters occupies total + 1 bytes */
    char *out = arena_alloc(a, total + 1u);
    if (out == NULL) {
        return NULL;
    }

    char *p = out;
    memcpy(p, dir, dir_len);
    p += dir_len;
    if (need_sep) {
        *p++ = '/';
    }
    memcpy(p, rel, rel_len);
    p += rel_len;
    *p = '\0';
    return out;
}

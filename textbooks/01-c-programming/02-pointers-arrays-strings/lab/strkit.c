/*
 * strkit.c - Lab 1.02 skeleton. YOU write the four functions.
 *
 * The stubs below compile and link so that `make test` runs, and every test fails.
 * Replace each stub; keep the signatures. Read strkit.h first: it is the specification.
 *
 * Rules: no malloc; nothing from <string.h> except memcpy, memcmp, memchr and strlen;
 * no strtol/strtoul/sscanf/atoi; no strtok.
 */
#include "strkit.h"

size_t sk_copy(char *dst, size_t dst_size, const char *src)
{
    /* TODO(lab): implement. */
    (void)dst;
    (void)dst_size;
    (void)src;
    return 0;
}

sk_status_t sk_parse_u32(const char *s, size_t len, uint32_t *out)
{
    /* TODO(lab): implement. Decide how you will detect overflow BEFORE it happens. */
    (void)s;
    (void)len;
    (void)out;
    return SK_ERR_ARG;
}

int sk_lookup(const char *const table[], size_t n, const char *s, size_t len)
{
    /* TODO(lab): implement. */
    (void)table;
    (void)n;
    (void)s;
    (void)len;
    return -1;
}

sk_status_t sk_split_args(char *line, char *argv[], size_t argv_cap, size_t *argc)
{
    /* TODO(lab): implement. Draw the buffer with a read position and a write position
     * before you write any code. */
    (void)line;
    (void)argv;
    (void)argv_cap;
    (void)argc;
    return SK_ERR_ARG;
}

/**
 * @file cnt_alloc.c
 * @brief Counting allocator implementation: see cnt_alloc.h.
 */
#include "cnt_alloc.h"

#include <stdlib.h>

static long live;       /* successful allocations minus frees */
static long attempts;   /* every call that asked for memory */
static long fail_after = -1; /* < 0: never fail on purpose */

/* One decision point for all three allocating functions. */
static int should_fail(void)
{
    attempts++;
    if (fail_after < 0) {
        return 0;
    }
    if (fail_after == 0) {
        return 1; /* budget used up: this attempt and all later ones fail */
    }
    fail_after--;
    return 0;
}

void *cnt_malloc(size_t size)
{
    if (should_fail()) {
        return NULL;
    }
    void *p = malloc(size);
    if (p != NULL) {
        live++;
    }
    return p;
}

void *cnt_calloc(size_t count, size_t size)
{
    if (should_fail()) {
        return NULL;
    }
    void *p = calloc(count, size);
    if (p != NULL) {
        live++;
    }
    return p;
}

void *cnt_realloc(void *ptr, size_t size)
{
    if (should_fail()) {
        return NULL; /* like the real thing: the old block is untouched and still owned */
    }
    void *p = realloc(ptr, size);
    if (p != NULL && ptr == NULL) {
        live++; /* realloc(NULL, n) is malloc(n): a new allocation */
    }
    return p; /* a successful resize replaces one live block with one live block */
}

void cnt_free(void *ptr)
{
    if (ptr != NULL) {
        live--;
    }
    free(ptr);
}

long cnt_live(void)
{
    return live;
}

long cnt_attempts(void)
{
    return attempts;
}

void cnt_fail_after(long n)
{
    fail_after = n;
}

void cnt_reset(void)
{
    live = 0;
    attempts = 0;
    fail_after = -1;
}

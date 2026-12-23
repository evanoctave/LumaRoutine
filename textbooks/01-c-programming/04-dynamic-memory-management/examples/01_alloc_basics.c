/**
 * @file 01_alloc_basics.c
 * @brief The contracts of malloc, calloc, realloc, free and aligned_alloc, as running code.
 *
 * Lines marked [impl] print values the C standard leaves to the implementation: they may
 * differ on your machine, and correct code must work with every permitted answer.
 * Build and run:  make run-basics
 */
#include <stdalign.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

/** A growable array of int: the canonical use of realloc. */
struct int_vec {
    int *data;       /* owned; NULL while capacity is 0 */
    size_t len;      /* elements in use */
    size_t capacity; /* elements allocated */
};

/**
 * Append one value, growing geometrically.
 * @return 0 on success, -1 if memory ran out (the vector is unchanged and still valid).
 */
static int int_vec_push(struct int_vec *v, int value)
{
    if (v->len == v->capacity) {
        size_t new_cap = (v->capacity == 0u) ? 4u : v->capacity * 2u;
        if (new_cap > SIZE_MAX / sizeof *v->data) {
            return -1; /* new_cap * sizeof would overflow */
        }
        /* The realloc rule: assign the result to a TEMPORARY. On failure realloc returns
         * NULL and leaves the old block allocated; `v->data = realloc(v->data, ...)` would
         * overwrite the only pointer to it and leak the whole array. */
        int *grown = realloc(v->data, new_cap * sizeof *v->data);
        if (grown == NULL) {
            return -1;
        }
        v->data = grown; /* the old pointer value is now invalid, even if it is equal */
        v->capacity = new_cap;
    }
    v->data[v->len++] = value;
    return 0;
}

int main(void)
{
    /* 1. malloc: size from the pointed-to type, result checked, contents indeterminate. */
    size_t n = 5;
    int *a = malloc(n * sizeof *a);
    if (a == NULL) {
        return 1;
    }
    for (size_t i = 0; i < n; i++) {
        a[i] = (int)(i * i); /* write before the first read */
    }
    printf("malloc : a[4] = %d\n", a[4]);

    /* 2. calloc: count and size separately, overflow-checked, all bytes zero. */
    int *z = calloc(n, sizeof *z);
    if (z == NULL) {
        free(a);
        return 1;
    }
    printf("calloc : z[0..4] = %d %d %d %d %d\n", z[0], z[1], z[2], z[3], z[4]);

    /* Why calloc takes two arguments: the product can wrap. (SIZE_MAX/4 + 2) * 4 is 5 more
     * than SIZE_MAX on every platform, so as a size_t it is 4. malloc(count * 4) would
     * "succeed" with a 4-byte block; calloc(count, 4) must detect the overflow and fail. */
    size_t count = SIZE_MAX / 4u + 2u;
    printf("wrap   : (SIZE_MAX/4 + 2) * 4 as size_t = %zu\n", count * 4u);
    printf("wrap   : guard `count > SIZE_MAX / 4` is %s\n",
           count > SIZE_MAX / 4u ? "true (reject the request)" : "false");

    /* 3. Zero-size request: NULL or a unique pointer that must not be dereferenced. */
    void *zero = malloc(0);
    printf("malloc : malloc(0) -> %s  [impl]\n", zero == NULL ? "NULL" : "non-NULL");
    free(zero); /* correct for both answers: free(NULL) does nothing */

    /* 4. realloc: grow a vector; count how often the block had to move. */
    struct int_vec v = {0};
    unsigned moves = 0;
    for (int i = 0; i < 1000; i++) {
        uintptr_t before = (uintptr_t)v.data; /* integer copy: comparing a stale POINTER */
        if (int_vec_push(&v, i) != 0) {       /* after realloc would be undefined */
            free(v.data);
            free(z);
            free(a);
            return 1;
        }
        if (before != 0u && before != (uintptr_t)v.data) {
            moves++;
        }
    }
    printf("realloc: len = %zu, capacity = %zu, v[999] = %d\n", v.len, v.capacity,
           v.data[999]);
    printf("realloc: block moved %u time(s) in 8 resizes  [impl]\n", moves);

    /* 5. Alignment: malloc suits any fundamental type; aligned_alloc goes beyond that. */
    printf("align  : alignof(max_align_t) = %zu  [impl]\n", alignof(max_align_t));
    printf("align  : malloc result %% alignof(max_align_t) = %zu\n",
           (size_t)((uintptr_t)a % alignof(max_align_t)));
    void *line = aligned_alloc(64, 128); /* size is a multiple of the alignment */
    if (line != NULL) {
        printf("align  : aligned_alloc(64, 128) %% 64 = %zu\n", (size_t)((uintptr_t)line % 64u));
    }
    free(line); /* aligned_alloc memory is released with plain free */

    /* 6. free: every allocation exactly once; order does not matter. */
    free(v.data);
    free(z);
    free(a);
    a = NULL; /* optional hygiene: a later accidental use now faults instead of corrupting */
    return 0;
}

/**
 * @file bug_use_after_free.c
 * @brief DELIBERATELY BROKEN: a pointer into a growable array is used after realloc moved
 *        the array (use-after-free through a stale alias).
 *
 * This file exists to show a tool report. Do not copy it. Build with: make bugs
 */
#include <stdio.h>
#include <stdlib.h>

struct int_vec {
    int *data;
    size_t len;
    size_t capacity;
};

static int vec_push(struct int_vec *v, int value)
{
    if (v->len == v->capacity) {
        size_t new_cap = (v->capacity == 0u) ? 4u : v->capacity * 2u;
        int *grown = realloc(v->data, new_cap * sizeof *grown);
        if (grown == NULL) {
            return -1;
        }
        v->data = grown; /* the vector is fine: it always uses the current pointer */
        v->capacity = new_cap;
    }
    v->data[v->len++] = value;
    return 0;
}

int main(void)
{
    struct int_vec v = {0};
    for (int i = 0; i < 4; i++) {
        if (vec_push(&v, i) != 0) {
            return 1;
        }
    }
    int *first = &v.data[0]; /* an alias into the vector's current block */

    if (vec_push(&v, 4) != 0) { /* capacity 4 -> 8: realloc may free the old block */
        return 1;
    }
    *first = 99; /* BUG: `first` still points into the block realloc released */

    printf("v[0] = %d\n", v.data[0]);
    free(v.data);
    return 0;
}

/**
 * @file 04_arena_demo.c
 * @brief A scratch arena reused once per work item: the allocation pattern that replaces
 *        "malloc a few temporaries, free them all before returning".
 * Build and run:  make run-arena
 */
#include "arena.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* Split `line` at commas into arena-allocated, NUL-terminated copies.
 * Returns the number of fields, or -1 if the arena ran out. */
static int split_fields(arena_t *scratch, const char *line, char **fields, int max_fields)
{
    int count = 0;
    while (count < max_fields) {
        size_t len = strcspn(line, ",");
        char *copy = arena_alloc(scratch, len + 1u, 1); /* char needs no alignment */
        if (copy == NULL) {
            return -1;
        }
        memcpy(copy, line, len);
        copy[len] = '\0';
        fields[count++] = copy;
        if (line[len] == '\0') {
            break;
        }
        line += len + 1u;
    }
    return count;
}

int main(void)
{
    static unsigned char scratch_mem[128]; /* sized from the measured peak, see the end */
    arena_t scratch;
    arena_init(&scratch, scratch_mem, sizeof scratch_mem);

    const char *lines[] = {"temp,23.5,C", "pressure,1013.2,hPa,ok", "humidity,41,%"};

    for (size_t i = 0; i < sizeof lines / sizeof lines[0]; i++) {
        arena_mark_t mark = arena_mark(&scratch); /* everything after this is temporary */

        char *fields[8];
        int n = split_fields(&scratch, lines[i], fields, 8);
        uint32_t *lengths = arena_alloc(&scratch, (size_t)(n > 0 ? n : 1) * sizeof *lengths,
                                        _Alignof(uint32_t));
        if (n < 0 || lengths == NULL) {
            fprintf(stderr, "scratch arena exhausted\n");
            return 1;
        }
        for (int k = 0; k < n; k++) {
            lengths[k] = (uint32_t)strlen(fields[k]);
        }
        printf("line %zu: %d fields, first \"%s\" at offset %td, arena used %zu\n", i, n,
               fields[0], fields[0] - (char *)scratch_mem, scratch.used);

        arena_release(&scratch, mark); /* one statement frees every temporary */
    }
    printf("after the loop: used %zu, peak %zu of %zu bytes\n", scratch.used, scratch.peak,
           scratch.capacity);
    return 0;
}

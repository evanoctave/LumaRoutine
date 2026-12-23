/**
 * @file 03_ffalloc_demo.c
 * @brief Worked example for chapter 1.04: drive the first-fit allocator and watch the heap.
 *
 * Every step prints the block map, so splitting, external fragmentation and coalescing are
 * visible as numbers. Build and run:  make run-ffalloc
 */
#include "ffalloc.h"

#include <stdio.h>

static unsigned char heap_mem[512]; /* the whole "heap": static storage, no OS involved */
static ff_heap_t heap;

static void print_block(size_t offset, size_t block_size, bool used, void *ctx)
{
    (void)ctx;
    printf("    [%3zu..%3zu) %3zu bytes  %s\n", offset, offset + block_size, block_size,
           used ? "USED" : "free");
}

static void show(const char *title)
{
    ff_stats_t s;
    ff_get_stats(&heap, &s);
    printf("%s\n", title);
    ff_walk(&heap, print_block, NULL);
    printf("    free %zu bytes in %zu block(s); largest request that fits: %zu; check: %s\n\n",
           s.free_bytes, s.free_blocks, s.largest_free, ff_check(&heap) ? "ok" : "CORRUPT");
}

int main(void)
{
    if (!ff_init(&heap, heap_mem, sizeof heap_mem)) {
        fprintf(stderr, "ff_init failed\n");
        return 1;
    }
    printf("header = %zu bytes per block\n\n", ff_header_size());
    show("1. after ff_init: one free block");

    void *a = ff_alloc(&heap, 24);
    void *b = ff_alloc(&heap, 100);
    void *c = ff_alloc(&heap, 24);
    void *d = ff_alloc(&heap, 60);
    show("2. a=24, b=100, c=24, d=60 allocated: each split the free block");

    (void)ff_free(&heap, b);
    show("3. b freed: a hole between a and c");

    void *e = ff_alloc(&heap, 120);
    show("4. e=120 does not fit the hole, so first fit takes it from the tail");

    void *f = ff_alloc(&heap, 150);
    ff_stats_t s;
    ff_get_stats(&heap, &s);
    printf("5. ff_alloc(150) -> %s with %zu bytes free: external fragmentation\n\n",
           f == NULL ? "NULL" : "a block", s.free_bytes);

    (void)ff_free(&heap, c);
    show("6. c freed: it coalesces with the hole in front of it");

    f = ff_alloc(&heap, 150);
    show("7. the same ff_alloc(150) now succeeds (exact fit, no split)");

    void *g = ff_alloc(&heap, 1);
    show("8. g=1: a 1-byte request costs a whole minimum block (internal fragmentation)");

    /* Two statements: the evaluation order of function arguments is unspecified. */
    bool first = ff_free(&heap, a);
    bool second = ff_free(&heap, a);
    printf("9. ff_free(a) -> %s, ff_free(a) again -> %s (double free rejected)\n\n",
           first ? "true" : "false", second ? "true" : "false");

    (void)ff_free(&heap, d);
    (void)ff_free(&heap, e);
    (void)ff_free(&heap, f);
    (void)ff_free(&heap, g);
    show("10. everything freed: coalescing has rebuilt the single block");
    return 0;
}

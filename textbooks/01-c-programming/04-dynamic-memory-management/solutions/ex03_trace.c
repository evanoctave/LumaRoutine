/**
 * @file ex03_trace.c
 * @brief Exercise 3: run the allocation trace on the chapter's first-fit allocator and print
 *        the block map after every step, so the hand trace can be checked against it.
 */
#include "ffalloc.h"

#include <stdalign.h>
#include <stdio.h>

static max_align_t heap_mem[256 / sizeof(max_align_t)];
static ff_heap_t heap;

static void print_block(size_t offset, size_t block_size, bool used, void *ctx)
{
    (void)ctx;
    printf("  [%3zu..%3zu) %s", offset, offset + block_size, used ? "USED" : "free");
}

static void show(const char *step)
{
    ff_stats_t s;
    ff_get_stats(&heap, &s);
    printf("%-18s", step);
    ff_walk(&heap, print_block, NULL);
    printf("   | free %zu\n", s.free_bytes);
}

int main(void)
{
    if (!ff_init(&heap, heap_mem, sizeof heap_mem)) {
        return 1;
    }
    if (ff_header_size() != 16u || alignof(max_align_t) != 16u) {
        printf("note: this platform's header/alignment is not 16 bytes; the numbers below\n"
               "differ from the worked solution, which assumes a 64-bit Linux/x86-64 host.\n");
    }
    void *p1 = ff_alloc(&heap, 20);
    show("p1 = alloc(20)");
    void *p2 = ff_alloc(&heap, 50);
    show("p2 = alloc(50)");
    void *p3 = ff_alloc(&heap, 8);
    show("p3 = alloc(8)");
    void *p4 = ff_alloc(&heap, 40);
    show("p4 = alloc(40)");
    (void)ff_free(&heap, p2);
    show("free(p2)");
    void *p5 = ff_alloc(&heap, 30);
    show("p5 = alloc(30)");
    void *p6 = ff_alloc(&heap, 60);
    show(p6 == NULL ? "p6 = alloc(60) NULL" : "p6 = alloc(60)");
    (void)ff_free(&heap, p3);
    show("free(p3)");
    void *p7 = ff_alloc(&heap, 33);
    show("p7 = alloc(33)");
    (void)ff_free(&heap, p4);
    show("free(p4)");
    void *p8 = ff_alloc(&heap, 60);
    show(p8 == NULL ? "p8 = alloc(60) NULL" : "p8 = alloc(60)");

    /* Leave the heap empty and consistent. */
    (void)ff_free(&heap, p1);
    (void)ff_free(&heap, p5);
    (void)ff_free(&heap, p7);
    (void)ff_free(&heap, p8);
    return ff_check(&heap) ? 0 : 1;
}

/*
 * alignment.c - alignment requirements of types, and the alignment the stack, static data
 * and malloc actually provide.
 *
 * Build and run:   make && ./alignment
 * The numbers are properties of the ABI (target + compiler), not of the C language.
 */
#include <inttypes.h>
#include <stdalign.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

/* Round `n` up to a multiple of `a`; `a` must be a power of two. This is the arithmetic a
 * compiler does to place every local and every section. */
static size_t round_up(size_t n, size_t a)
{
    return (n + (a - 1u)) & ~(a - 1u);
}

static char s_one_byte;
static double s_double;
static alignas(64) uint8_t s_cache_line[64]; /* over-aligned on request (C11 alignas) */

static void report(const char *name, uintptr_t address, size_t alignment)
{
    printf("  %-22s 0x%012" PRIxPTR "  address %% %2zu = %zu\n", name, address, alignment,
           (size_t)(address % alignment));
}

int main(void)
{
    char c = 'x';
    short s = 1;
    int i = 2;
    double d = 3.0;
    max_align_t widest;
    void *heap = malloc(1);

    if (heap == NULL) {
        return EXIT_FAILURE;
    }
    (void)c;
    (void)s;
    (void)i;
    (void)d;
    (void)widest;

    puts("alignment requirement of each type (alignof):");
    printf("  char %zu, short %zu, int %zu, long %zu, long long %zu, float %zu, double %zu,\n"
           "  void* %zu, max_align_t %zu\n",
           alignof(char), alignof(short), alignof(int), alignof(long), alignof(long long),
           alignof(float), alignof(double), alignof(void *), alignof(max_align_t));

    puts("\nautomatic objects (stack):");
    report("char c", (uintptr_t)&c, alignof(char));
    report("short s", (uintptr_t)&s, alignof(short));
    report("int i", (uintptr_t)&i, alignof(int));
    report("double d", (uintptr_t)&d, alignof(double));
    report("max_align_t widest", (uintptr_t)&widest, alignof(max_align_t));

    puts("\nstatic objects:");
    report("char s_one_byte", (uintptr_t)&s_one_byte, alignof(char));
    report("double s_double", (uintptr_t)&s_double, alignof(double));
    report("alignas(64) s_cache_line", (uintptr_t)s_cache_line, 64);

    puts("\nallocated object:");
    report("malloc(1)", (uintptr_t)heap, alignof(max_align_t));

    puts("\nround_up(n, a) = (n + a - 1) & ~(a - 1):");
    printf("  round_up(13, 4) = %zu, round_up(13, 8) = %zu, round_up(16, 8) = %zu, "
           "round_up(41, 16) = %zu\n",
           round_up(13, 4), round_up(13, 8), round_up(16, 8), round_up(41, 16));

    free(heap);
    return EXIT_SUCCESS;
}

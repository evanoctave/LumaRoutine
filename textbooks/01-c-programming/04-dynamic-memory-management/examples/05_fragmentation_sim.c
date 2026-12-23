/**
 * @file 05_fragmentation_sim.c
 * @brief Long-running mixed-size workload on the first-fit allocator: watch external
 *        fragmentation build while the amount of live data stays roughly constant.
 *
 * The workload is deterministic (fixed-seed xorshift), so the printed table is reproducible.
 * Build and run:  make run-frag
 */
#include "ffalloc.h"

#include <stdint.h>
#include <stdio.h>

#define HEAP_BYTES (64u * 1024u)
#define SLOTS      240u     /* at most this many objects alive at once */
#define STEPS      400000u
#define REPORT     50000u
#define PROBE      4096u    /* "can I still get one 4 KiB buffer?" */

static max_align_t heap_mem[HEAP_BYTES / sizeof(max_align_t)];
static ff_heap_t heap;

static uint32_t rng_state = 0x9E3779B9u;
static uint32_t rng_next(void)
{
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    return rng_state;
}

/* Nine requests in ten are small (16..271 bytes); one in ten is large (1..3 KiB): the mix
 * a firmware that juggles short messages and occasional big buffers would produce. */
static size_t pick_size(void)
{
    if (rng_next() % 10u == 0u) {
        return 1024u + rng_next() % 2048u;
    }
    return 16u + rng_next() % 256u;
}

int main(void)
{
    static void *slot[SLOTS];
    unsigned long failed = 0;      /* ff_alloc returned NULL */
    unsigned long frag_failed = 0; /* ...although the total free space was sufficient */

    if (!ff_init(&heap, heap_mem, sizeof heap_mem)) {
        return 1;
    }
    printf("heap %u bytes, up to %u live objects, probe request %u bytes\n\n", HEAP_BYTES,
           SLOTS, PROBE);
    printf("%8s %7s %7s %6s %8s %5s %7s %7s  %s\n", "step", "used", "free", "holes",
           "largest", "F", "failed", "(frag)", "probe");

    for (unsigned long step = 1; step <= STEPS; step++) {
        size_t i = rng_next() % SLOTS;
        if (slot[i] != NULL) {
            (void)ff_free(&heap, slot[i]);
            slot[i] = NULL;
        } else {
            size_t want = pick_size();
            slot[i] = ff_alloc(&heap, want);
            if (slot[i] == NULL) {
                ff_stats_t s;
                ff_get_stats(&heap, &s);
                failed++;
                if (s.free_bytes >= want + ff_header_size()) {
                    frag_failed++; /* enough bytes in total, but in no single block */
                }
            }
        }
        if (step % REPORT == 0u) {
            ff_stats_t s;
            ff_get_stats(&heap, &s);
            /* F = 1 - largest/free: 0 when all free memory is one block, -> 1 when it
             * is scattered in pieces much smaller than the total. */
            double f = (s.free_bytes == 0u)
                           ? 0.0
                           : 1.0 - (double)(s.largest_free + ff_header_size()) /
                                       (double)s.free_bytes;
            printf("%8lu %7zu %7zu %6zu %8zu %5.2f %7lu %7lu  %s\n", step, s.used_bytes,
                   s.free_bytes, s.free_blocks, s.largest_free, f, failed, frag_failed,
                   s.largest_free >= PROBE ? "fits" : "FAILS");
        }
    }
    if (!ff_check(&heap)) {
        fprintf(stderr, "heap corrupted\n");
        return 1;
    }
    return 0;
}

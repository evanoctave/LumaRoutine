/*
 * frames.c - make stack frames visible without any assembly.
 *
 * Each active call owns a frame. Taking the address of a local in every level of a call
 * chain shows (1) the direction of growth, (2) that every frame of the same function has
 * the same size, and (3) that a frame is reused by the next call after a return.
 *
 * Build and run:   make && ./frames
 * Frame sizes depend on the compiler, the optimisation level and the target; the relations
 * between the numbers are what matters.
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>

#define MAX_DEPTH 5

static uintptr_t g_address_at[MAX_DEPTH + 1];

/* Not a tail call: `checksum` is used after the recursive call returns, so the compiler
 * must keep this frame alive while the deeper ones exist. */
static unsigned descend(int depth)
{
    volatile unsigned char scratch[48]; /* part of this frame; volatile keeps it in memory */
    unsigned checksum;

    scratch[0] = (unsigned char)depth;
    g_address_at[depth] = (uintptr_t)&scratch[0];
    checksum = scratch[0];
    if (depth < MAX_DEPTH) {
        checksum += descend(depth + 1);
    }
    return checksum;
}

/* Both helpers record where their one local lives. The address is stored as an integer:
 * handing out a POINTER to a local that outlives the call is the bug in bug_dangling.c. */
static uintptr_t g_slot;

static void first_call(void)
{
    volatile int local = 0;

    g_slot = (uintptr_t)&local;
}

static void second_call(void)
{
    volatile int different_function_same_bytes = 1;

    g_slot = (uintptr_t)&different_function_same_bytes;
}

int main(void)
{
    unsigned checksum = descend(1);
    intptr_t step = (intptr_t)(g_address_at[2] - g_address_at[1]);
    uintptr_t first;
    uintptr_t second;
    int depth;

    for (depth = 1; depth <= MAX_DEPTH; depth++) {
        printf("descend(depth=%d): scratch at 0x%012" PRIxPTR, depth, g_address_at[depth]);
        if (depth > 1) {
            printf("  (%+" PRIdPTR " bytes from its caller's)",
                   (intptr_t)(g_address_at[depth] - g_address_at[depth - 1]));
        }
        putchar('\n');
    }
    printf("checksum %u\n", checksum);
    printf("the stack grows %s on this machine; one frame of descend() is %" PRIdPTR " bytes\n",
           step < 0 ? "DOWN (towards lower addresses)" : "UP (towards higher addresses)",
           step < 0 ? -step : step);

    /* Two calls made one after the other from the same place start at the same stack
     * pointer, so their frames overlap: the memory is recycled the moment a call returns. */
    first_call();
    first = g_slot;
    second_call();
    second = g_slot;
    printf("local of 1st call at 0x%012" PRIxPTR ", local of 2nd call at 0x%012" PRIxPTR
           " -> %s\n",
           first, second,
           first == second ? "the same bytes, reused" : "different slots in this build");
    return 0;
}

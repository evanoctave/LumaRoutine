/* _Atomic, _Alignas, _Noreturn and the volatile rule for setjmp. */
#include <setjmp.h>
#include <stdalign.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

static atomic_uint events;                  /* same as _Atomic unsigned      */
static _Alignas(32) uint8_t dma_buffer[64]; /* e.g. to match a cache line    */

_Static_assert(alignof(uint32_t) <= 32, "buffer alignment too weak");

static jmp_buf recovery;

static _Noreturn void fail(const char *why)
{
    fprintf(stderr, "recovering from: %s\n", why);
    longjmp(recovery, 1);
}

int main(void)
{
    atomic_fetch_add(&events, 1u); /* one indivisible read-modify-write */
    atomic_fetch_add(&events, 1u);
    printf("events = %u, lock-free: %s\n", atomic_load(&events),
           atomic_is_lock_free(&events) ? "yes" : "no");

    printf("dma_buffer %% 32 = %u\n", (unsigned)((uintptr_t)dma_buffer % 32u));

    /* Modified between setjmp and longjmp, read afterwards: must be volatile,
     * otherwise its value after the jump is indeterminate (C11 7.13.2.1). */
    volatile int attempts = 0;
    if (setjmp(recovery) != 0) {
        printf("back in main, attempts = %d\n", attempts);
    }
    attempts++;
    if (attempts < 3) {
        fail("simulated error");
    }
    printf("done after %d attempts\n", attempts);
    return EXIT_SUCCESS;
}

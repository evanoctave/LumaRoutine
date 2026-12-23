/* Host tests for ring.h: boundary cases, counter wrap-around, and a two-thread stress run.
 * The threads stand in for "two independent contexts"; an ISR is not a thread, but a queue
 * that is correct for two cores is also correct for a handler and the code it interrupts. */
#include <assert.h>
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include "ring.h"

#define TRANSFERS 200000u

static void boundaries(uint32_t start)
{
    ring_t r = {0};
    atomic_store(&r.head, start);
    atomic_store(&r.tail, start);
    uint8_t b = 0;
    assert(!ring_pop(&r, &b));
    for (uint32_t i = 0; i < RING_CAPACITY; i++) {
        assert(ring_push(&r, (uint8_t)i));
    }
    assert(!ring_push(&r, 0xEE));                 /* full: all 16 slots usable */
    for (uint32_t i = 0; i < RING_CAPACITY; i++) {
        assert(ring_pop(&r, &b) && b == (uint8_t)i);
    }
    assert(!ring_pop(&r, &b));
}

static ring_t shared;

static void *producer(void *arg)
{
    (void)arg;
    for (uint32_t i = 0; i < TRANSFERS; i++) {
        while (!ring_push(&shared, (uint8_t)i)) {
            sched_yield();
        }
    }
    return NULL;
}

int main(void)
{
    boundaries(0u);
    boundaries(0xFFFFFFF8u);                      /* indices wrap mid-test */

    pthread_t t;
    assert(pthread_create(&t, NULL, producer, NULL) == 0);
    for (uint32_t i = 0; i < TRANSFERS; i++) {
        uint8_t b;
        while (!ring_pop(&shared, &b)) {
            sched_yield();
        }
        assert(b == (uint8_t)i);                  /* no loss, duplication or reordering */
    }
    assert(pthread_join(t, NULL) == 0);
    printf("ring_test: boundaries, wrap and %u transfers passed\n", (unsigned)TRANSFERS);
    return 0;
}

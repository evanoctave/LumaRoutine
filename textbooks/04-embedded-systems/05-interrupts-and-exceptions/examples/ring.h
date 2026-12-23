/**
 * @file ring.h
 * @brief Single-producer single-consumer byte queue for one ISR and one consumer.
 *
 * Contract: exactly one context calls ring_push() and exactly one context calls ring_pop().
 * `head` is written only by the producer, `tail` only by the consumer. Both count forever and
 * wrap modulo 2^32; `head - tail` is the number of bytes stored.
 */
#ifndef CH_RING_H
#define CH_RING_H

#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>

#define RING_CAPACITY 16u
_Static_assert((RING_CAPACITY & (RING_CAPACITY - 1u)) == 0u, "capacity must be a power of two");

typedef struct {
    _Atomic uint32_t head;
    _Atomic uint32_t tail;
    uint8_t data[RING_CAPACITY];
} ring_t;

/** Producer side. @return false (byte not stored) if the queue is full. */
static inline bool ring_push(ring_t *r, uint8_t byte)
{
    uint32_t head = atomic_load_explicit(&r->head, memory_order_relaxed);  /* ours */
    uint32_t tail = atomic_load_explicit(&r->tail, memory_order_acquire);
    if (head - tail == RING_CAPACITY) {
        return false;
    }
    r->data[head & (RING_CAPACITY - 1u)] = byte;
    /* release: the byte must be visible before the new head is */
    atomic_store_explicit(&r->head, head + 1u, memory_order_release);
    return true;
}

/** Consumer side. @return false if the queue is empty. */
static inline bool ring_pop(ring_t *r, uint8_t *byte)
{
    uint32_t tail = atomic_load_explicit(&r->tail, memory_order_relaxed);  /* ours */
    uint32_t head = atomic_load_explicit(&r->head, memory_order_acquire);
    if (head == tail) {
        return false;
    }
    *byte = r->data[tail & (RING_CAPACITY - 1u)];
    /* release: finish reading the slot before handing it back to the producer */
    atomic_store_explicit(&r->tail, tail + 1u, memory_order_release);
    return true;
}

#endif /* CH_RING_H */

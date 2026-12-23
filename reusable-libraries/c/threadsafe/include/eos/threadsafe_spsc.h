/**
 * @file threadsafe_spsc.h
 * @brief Single-producer single-consumer (SPSC) lock-free queue of fixed-size elements.
 *
 * Exactly ONE context may push and exactly ONE (other) context may pop. Under that contract
 * the two never block each other: every call finishes in a bounded number of its own steps no
 * matter what the other side does (the queue is "wait-free"). That is the property needed
 * between an interrupt handler and a main loop, or between a real-time thread and a
 * best-effort one. With two producers, or two consumers, the queue silently corrupts itself:
 * use eos/threadsafe_queue.h instead.
 *
 * Elements are copied by value. The caller supplies the storage. The only requirements on the
 * platform are C11 <stdatomic.h> with a lock-free `size_t` and `memcpy`; no OS is involved, so
 * this file also compiles freestanding (see the README for what was and was not verified).
 *
 * The memory orderings are explained statement by statement in src/threadsafe_spsc.c.
 */
#ifndef EOS_THREADSAFE_SPSC_H
#define EOS_THREADSAFE_SPSC_H

#include <stddef.h>
#include <stdint.h>

#ifndef __cplusplus
#include <stdalign.h>
#endif
#include <stdatomic.h>

#include "eos/status.h"

/**
 * Alignment that keeps the producer's index and the consumer's index in different cache
 * lines. Without it both live in one line, and every push invalidates the line the consumer
 * is using and vice versa ("false sharing"): still correct, just slower. 64 bytes fits x86-64
 * and most Arm cores. Override with -DEOS_THREADSAFE_CACHELINE=<n>: a larger value for CPUs
 * with larger lines, or the alignment of size_t on a single-core microcontroller without a
 * cache, where the padding would only waste RAM.
 */
#ifndef EOS_THREADSAFE_CACHELINE
#define EOS_THREADSAFE_CACHELINE 64
#endif

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Queue object. Caller-owned; initialise with eos_threadsafe_spsc_init(), then do not copy or
 * move it. Treat the members as private.
 *
 * `head` and `tail` are free-running counters, not slot numbers: they only ever increase (and
 * wrap with size_t). The slot is `counter & mask`, the fill level is `tail - head`.
 */
typedef struct eos_threadsafe_spsc {
    /** Count of elements popped so far. Written only by the consumer. */
    alignas(EOS_THREADSAFE_CACHELINE) atomic_size_t head;
    /** Count of elements pushed so far. Written only by the producer. */
    alignas(EOS_THREADSAFE_CACHELINE) atomic_size_t tail;
    /** Everything below is written by init and read-only afterwards. */
    alignas(EOS_THREADSAFE_CACHELINE) unsigned char *storage;
    size_t elem_size; /**< bytes per element */
    size_t mask;      /**< capacity - 1; capacity is a power of two */
} eos_threadsafe_spsc_t;

/**
 * @brief Initialise an empty queue on caller-supplied storage.
 * @param q            queue object.
 * @param storage      buffer that holds the elements; must outlive the queue. No alignment
 *                     requirement (elements are copied bytewise).
 * @param storage_size size of @p storage in bytes; `storage_size / elem_size` is the capacity
 *                     and must be a power of two (1, 2, 4, ...). All of it is usable: no slot
 *                     is sacrificed to tell "full" from "empty".
 * @param elem_size    size of one element in bytes, at least 1.
 * @retval EOS_OK      ready.
 * @retval EOS_ERR_ARG NULL pointer, zero size, @p storage_size not a multiple of
 *                     @p elem_size, or a capacity that is not a power of two.
 * @note O(1). Must complete before either side uses the queue, and the object must reach the
 *       other thread through something that synchronises (thread creation, a mutex, ...).
 */
eos_status_t eos_threadsafe_spsc_init(eos_threadsafe_spsc_t *q, void *storage,
                                      size_t storage_size, size_t elem_size);

/**
 * @brief Append a copy of one element. PRODUCER SIDE ONLY.
 * @retval EOS_OK       stored; the consumer can now pop it.
 * @retval EOS_ERR_FULL no room at the moment the consumer's progress was read.
 * @retval EOS_ERR_ARG  @p q or @p elem is NULL.
 * @note O(elem_size), wait-free, never blocks. ISR-safe. Only one context may ever call it
 *       (calls from the producer thread AND an interrupt handler would be two producers).
 */
eos_status_t eos_threadsafe_spsc_push(eos_threadsafe_spsc_t *q, const void *elem);

/**
 * @brief Remove the oldest element. CONSUMER SIDE ONLY.
 * @param q    queue.
 * @param elem receives the element (`elem_size` bytes); unchanged unless EOS_OK.
 * @retval EOS_OK        @p elem holds the element.
 * @retval EOS_ERR_EMPTY nothing stored at the moment the producer's progress was read.
 * @retval EOS_ERR_ARG   @p q or @p elem is NULL.
 * @note O(elem_size), wait-free, never blocks. ISR-safe. Only one context may ever call it.
 */
eos_status_t eos_threadsafe_spsc_pop(eos_threadsafe_spsc_t *q, void *elem);

/**
 * @brief Number of stored elements, 0 .. capacity (0 when @p q is NULL).
 *
 * Exact when the other side is idle. Otherwise: called by the producer it never
 * under-reports (the consumer can only have removed more), called by the consumer it never
 * over-reports (the producer can only have added more), and from a third thread it is only
 * an estimate.
 *
 * @note O(1), wait-free. Callable from any context.
 */
size_t eos_threadsafe_spsc_count(const eos_threadsafe_spsc_t *q);

/**
 * @brief Capacity in elements fixed at init (0 when @p q is NULL).
 */
size_t eos_threadsafe_spsc_capacity(const eos_threadsafe_spsc_t *q);

#ifdef __cplusplus
}
#endif

#endif /* EOS_THREADSAFE_SPSC_H */

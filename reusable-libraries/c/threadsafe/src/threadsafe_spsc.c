/**
 * @file threadsafe_spsc.c
 * @brief Single-producer single-consumer lock-free ring, with every memory ordering justified.
 *
 * ## Why this works without a lock
 *
 * A lock is needed when two threads write the same variable. Here they never do:
 *
 *   tail   written only by the producer   (read by both)
 *   head   written only by the consumer   (read by both)
 *   slot i written by the producer while i is outside [head, tail),
 *          read by the consumer while i is inside [head, tail)
 *
 * So ownership of each slot passes back and forth, and the hand-over points are the two index
 * stores. All that remains is to make each hand-over *visible in the right order* to the
 * other thread. That is what the memory orderings below are for.
 *
 * ## The one rule being applied
 *
 * A store with `memory_order_release` and a load with `memory_order_acquire` that reads the
 * value it wrote form a "happens-before" edge: everything the storing thread did before the
 * store is guaranteed to be visible to the loading thread after the load. Plain (non-atomic)
 * memory accessed on both sides of such an edge is not a data race.
 *
 * `memory_order_relaxed` gives atomicity of that one access and nothing else: no ordering
 * with respect to any other memory.
 *
 * `memory_order_seq_cst` (the default of atomic_load/atomic_store) additionally puts all such
 * operations of all threads in one global order. Nothing here needs that, and on x86 a
 * seq_cst store costs a full memory barrier, so it is not used. The orderings chosen are the
 * weakest that are correct - not for speed's sake alone, but because each one then documents
 * exactly what the code relies on.
 */
#include "eos/threadsafe_spsc.h"

#include <string.h>

#include "eos/compiler.h"

/* "Lock-free" is a promise the target must be able to keep. If size_t atomics needed a hidden
 * lock (as on cores without atomic instructions, where the compiler calls into libatomic),
 * the queue would no longer be safe between an interrupt handler and the code it interrupts.
 * size_t has the width of a pointer on every ABI this library targets, hence the pointer
 * macro. Value 2 means "always lock-free". */
EOS_STATIC_ASSERT(ATOMIC_POINTER_LOCK_FREE == 2,
                  "eos_threadsafe_spsc needs lock-free size_t atomics on this target");

eos_status_t eos_threadsafe_spsc_init(eos_threadsafe_spsc_t *q, void *storage,
                                      size_t storage_size, size_t elem_size)
{
    if ((q == NULL) || (storage == NULL) || (elem_size == 0u) || (storage_size == 0u) ||
        ((storage_size % elem_size) != 0u)) {
        return EOS_ERR_ARG;
    }
    const size_t capacity = storage_size / elem_size;
    /* A power of two is required for two reasons:
     *  1. slot = counter & mask, with no division (Cortex-M0 has no divide instruction);
     *  2. the counters wrap at 2^N (N = bits in size_t). Only when the capacity divides 2^N
     *     does `counter & mask` continue seamlessly across that wrap. */
    if (!EOS_IS_POW2(capacity)) {
        return EOS_ERR_ARG;
    }
    q->storage = (unsigned char *)storage;
    q->elem_size = elem_size;
    q->mask = capacity - 1u;
    /* atomic_init: plain initialisation, not a synchronised store. Legal because no other
     * thread can see the object yet (the header requires init to finish first). */
    atomic_init(&q->head, 0u);
    atomic_init(&q->tail, 0u);
    return EOS_OK;
}

eos_status_t eos_threadsafe_spsc_push(eos_threadsafe_spsc_t *q, const void *elem)
{
    if ((q == NULL) || (elem == NULL)) {
        return EOS_ERR_ARG;
    }

    /* [P1] tail: relaxed.
     * Only the producer - this thread - ever writes tail, so the value read is simply the one
     * this thread stored last. There is no other writer to order against. */
    const size_t tail = atomic_load_explicit(&q->tail, memory_order_relaxed);

    /* [P2] head: acquire. Pairs with the consumer's release store [C4].
     * The value says "slots below head have been read out". acquire guarantees that the
     * consumer's memcpy OUT of those slots happens-before this point, so overwriting one of
     * them in [P3] cannot race with the consumer still reading it.
     * A stale (older) head is harmless: the queue merely looks fuller than it is, and the
     * worst outcome is a spurious EOS_ERR_FULL. */
    const size_t head = atomic_load_explicit(&q->head, memory_order_acquire);

    /* Unsigned subtraction gives the fill level even after the counters have wrapped. */
    if ((size_t)(tail - head) > q->mask) {
        return EOS_ERR_FULL; /* tail - head == capacity */
    }

    /* [P3] plain memcpy, no atomics.
     * Slot `tail` is outside [head, tail), so by the ownership rule the consumer does not
     * touch it: it cannot know the slot exists until [P4] publishes it. */
    memcpy(&q->storage[(tail & q->mask) * q->elem_size], elem, q->elem_size);

    /* [P4] tail: release. Pairs with the consumer's acquire load [C2].
     * This store is the publication of the element. release guarantees that a consumer which
     * sees the new tail also sees the bytes written in [P3].
     * With relaxed instead, nothing would order the memcpy before the store as seen from the
     * other thread: the compiler or a weakly-ordered CPU (Arm, RISC-V, POWER) may make the new
     * tail visible first, and the consumer would copy out stale bytes. That is the classic
     * bug of hand-written SPSC queues. On x86 it usually stays hidden, because an x86 CPU
     * never reorders two stores (only the compiler could), which is why "it worked on my PC"
     * proves nothing here. */
    atomic_store_explicit(&q->tail, tail + 1u, memory_order_release);
    return EOS_OK;
}

eos_status_t eos_threadsafe_spsc_pop(eos_threadsafe_spsc_t *q, void *elem)
{
    if ((q == NULL) || (elem == NULL)) {
        return EOS_ERR_ARG;
    }

    /* [C1] head: relaxed. Only the consumer - this thread - ever writes head (mirror of [P1]). */
    const size_t head = atomic_load_explicit(&q->head, memory_order_relaxed);

    /* [C2] tail: acquire. Pairs with the producer's release store [P4].
     * Seeing tail == n guarantees that the bytes of every element below n are visible, which
     * is what makes the memcpy in [C3] read a completely written element.
     * A stale (older) tail is harmless: the worst outcome is a spurious EOS_ERR_EMPTY. */
    const size_t tail = atomic_load_explicit(&q->tail, memory_order_acquire);

    if (head == tail) {
        return EOS_ERR_EMPTY;
    }

    /* [C3] plain memcpy, no atomics.
     * Slot `head` is inside [head, tail): the producer finished writing it before [P4] and
     * will not write it again until [C4] hands it back. */
    memcpy(elem, &q->storage[(head & q->mask) * q->elem_size], q->elem_size);

    /* [C4] head: release. Pairs with the producer's acquire load [P2].
     * This store hands the slot back. release guarantees that the read in [C3] is complete,
     * from the producer's point of view, before the producer may overwrite the slot. With
     * relaxed, the producer could overwrite the slot while this thread is still copying out
     * of it: a torn element. */
    atomic_store_explicit(&q->head, head + 1u, memory_order_release);
    return EOS_OK;
}

size_t eos_threadsafe_spsc_count(const eos_threadsafe_spsc_t *q)
{
    if (q == NULL) {
        return 0u;
    }
    /* Two separate loads are not one consistent snapshot: the other side (or, for a third
     * thread, both sides) can move in between. Loading head FIRST bounds the damage: the tail
     * read afterwards is at least as new, so the difference cannot go "negative" (which,
     * being unsigned, would be a huge number). It can exceed the capacity for a third-party
     * caller, hence the clamp. acquire only so that a caller who acts on the count has the
     * same visibility guarantees as push and pop; relaxed would return the same numbers. */
    const size_t head = atomic_load_explicit(&q->head, memory_order_acquire);
    const size_t tail = atomic_load_explicit(&q->tail, memory_order_acquire);
    const size_t count = (size_t)(tail - head);
    const size_t capacity = q->mask + 1u;
    return (count > capacity) ? capacity : count;
}

size_t eos_threadsafe_spsc_capacity(const eos_threadsafe_spsc_t *q)
{
    return (q == NULL) ? 0u : (q->mask + 1u);
}

/**
 * @file threadsafe_queue.c
 * @brief Bounded blocking queue: the classic two-semaphore bounded buffer, plus close().
 *
 * ## The open queue
 *
 * Three OSAL objects do all the work:
 *
 *   lock    mutex      protects the ring (storage bytes, head, tail, count) and `closed`
 *   items   semaphore  one unit per element that a pop is entitled to take
 *   spaces  semaphore  one unit per free slot that a push is entitled to fill
 *
 * A push first takes a unit of `spaces` (this is where it blocks when the queue is full),
 * then copies the element in under the lock, then gives a unit of `items`. A pop mirrors it.
 * Because a unit is a reservation made BEFORE the lock is taken, nobody ever waits while
 * holding the lock, and the lock is held only for one memcpy.
 *
 * Invariants while the queue is open ("units" = in the semaphore + taken but not yet used):
 *
 *   units(items)  <= count                a pop that holds a unit always finds an element
 *   units(spaces) <= capacity - count     a push that holds a unit always finds a free slot
 *
 * ## close()
 *
 * The OSAL has no "wake everybody" primitive (FreeRTOS semaphores have none either), so close
 * uses a relay. It sets `closed` under the lock and gives ONE extra unit - the wake-up unit -
 * to each semaphore. Every thread that takes a unit and then sees `closed` gives a unit
 * straight back before returning. The wake-up unit is thus handed from waiter to waiter and
 * is never used up: every thread blocked now, and every thread that arrives later, gets
 * through the semaphore.
 *
 * Once `closed` is set, units stop meaning "an element is reserved for you": the semaphores
 * are only a way to wake up, and the truth is `count` read under the lock.
 *
 * Neither semaphore can exceed capacity + 1 units (see the comments at each give), which is
 * the ceiling they are created with.
 */
#include "eos/threadsafe_queue.h"

#include <assert.h>
#include <string.h>

#include "eos/compiler.h"

/* The mutex is created by init and only used through these two functions, always correctly
 * paired, so a failure can only mean memory corruption or a destroyed queue. */
static void queue_lock(eos_threadsafe_queue_t *q)
{
    const eos_status_t st = eos_osal_mutex_lock(&q->lock);
    assert(st == EOS_OK);
    EOS_UNUSED(st);
}

static void queue_unlock(eos_threadsafe_queue_t *q)
{
    const eos_status_t st = eos_osal_mutex_unlock(&q->lock);
    assert(st == EOS_OK);
    EOS_UNUSED(st);
}

/* Give one unit. The ceiling can never be hit if the invariants hold, so an error here is an
 * internal fault, reported as such rather than ignored. */
static eos_status_t give_unit(eos_osal_sem_t *sem)
{
    const eos_status_t st = eos_osal_sem_give(sem);
    assert(st == EOS_OK);
    return (st == EOS_OK) ? EOS_OK : EOS_ERR_INTERNAL;
}

/* Advance a ring index by one slot. A compare is cheaper than `%` and cannot overflow. */
static size_t next_slot(const eos_threadsafe_queue_t *q, size_t slot)
{
    return ((slot + 1u) == q->capacity) ? 0u : (slot + 1u);
}

eos_status_t eos_threadsafe_queue_init(eos_threadsafe_queue_t *q, void *storage,
                                       size_t storage_size, size_t elem_size)
{
    if ((q == NULL) || (storage == NULL) || (elem_size == 0u) || (storage_size == 0u) ||
        ((storage_size % elem_size) != 0u)) {
        return EOS_ERR_ARG;
    }
    const size_t capacity = storage_size / elem_size;
    /* The semaphores count in uint32_t and need room for capacity + 1 units. */
    if (capacity > (size_t)(UINT32_MAX - 1u)) {
        return EOS_ERR_ARG;
    }
    const uint32_t max_units = (uint32_t)capacity + 1u;

    eos_status_t st = eos_osal_mutex_init(&q->lock);
    if (st != EOS_OK) {
        return st;
    }
    st = eos_osal_sem_init(&q->items, 0u, max_units);
    if (st != EOS_OK) {
        (void)eos_osal_mutex_destroy(&q->lock);
        return st;
    }
    st = eos_osal_sem_init(&q->spaces, (uint32_t)capacity, max_units);
    if (st != EOS_OK) {
        (void)eos_osal_sem_destroy(&q->items);
        (void)eos_osal_mutex_destroy(&q->lock);
        return st;
    }

    q->storage = (unsigned char *)storage;
    q->elem_size = elem_size;
    q->capacity = capacity;
    q->head = 0u;
    q->tail = 0u;
    q->count = 0u;
    q->closed = false;
    return EOS_OK;
}

eos_status_t eos_threadsafe_queue_destroy(eos_threadsafe_queue_t *q)
{
    if (q == NULL) {
        return EOS_ERR_ARG;
    }
    /* Destroy all three even if one fails, and report the first failure. */
    const eos_status_t st_items = eos_osal_sem_destroy(&q->items);
    const eos_status_t st_spaces = eos_osal_sem_destroy(&q->spaces);
    const eos_status_t st_lock = eos_osal_mutex_destroy(&q->lock);
    if (st_items != EOS_OK) {
        return st_items;
    }
    return (st_spaces != EOS_OK) ? st_spaces : st_lock;
}

/*
 * Shared body of push and try_push; they differ only in the timeout and in the name of the
 * "no space" outcome (EOS_ERR_TIMEOUT after waiting, EOS_ERR_FULL when asked not to wait).
 */
static eos_status_t push_common(eos_threadsafe_queue_t *q, const void *elem, uint32_t timeout_ms,
                                eos_status_t status_if_no_space)
{
    if ((q == NULL) || (elem == NULL)) {
        return EOS_ERR_ARG;
    }

    /* Step 1: reserve a free slot. The only place a push waits. On a closed queue this
     * returns promptly because of the wake-up unit. */
    const eos_status_t wait = eos_osal_sem_take(&q->spaces, timeout_ms);
    if ((wait != EOS_OK) && (wait != EOS_ERR_TIMEOUT)) {
        return EOS_ERR_INTERNAL;
    }
    const bool have_unit = (wait == EOS_OK);

    /* Step 2: under the lock, decide and (if allowed) store. `closed` must be read under the
     * same lock that close() sets it under: that is what makes "every push after close fails"
     * exact rather than approximate. */
    queue_lock(q);
    const bool closed = q->closed;
    if (!closed && have_unit) {
        assert(q->count < q->capacity); /* guaranteed by the reservation */
        memcpy(&q->storage[q->tail * q->elem_size], elem, q->elem_size);
        q->tail = next_slot(q, q->tail);
        q->count++;
    }
    queue_unlock(q);

    /* Step 3: after unlocking, pass on what other threads are waiting for. */
    if (closed) {
        if (have_unit) {
            /* Relay: hand the unit back so that the next blocked or late push also wakes.
             * Every taker of `spaces` on a closed queue does this, so the number of units
             * can only return to what it was: no overflow, and never zero for long. */
            (void)give_unit(&q->spaces);
        }
        return EOS_ERR_CLOSED;
    }
    if (!have_unit) {
        return status_if_no_space;
    }
    /* One more element for a pop. units(items) <= count <= capacity, +1 if a close() slips
     * in between the unlock above and this give: at most capacity + 1. */
    return give_unit(&q->items);
}

/* Shared body of pop and try_pop (EOS_ERR_TIMEOUT versus EOS_ERR_EMPTY). */
static eos_status_t pop_common(eos_threadsafe_queue_t *q, void *elem, uint32_t timeout_ms,
                               eos_status_t status_if_no_item)
{
    if ((q == NULL) || (elem == NULL)) {
        return EOS_ERR_ARG;
    }

    /* Step 1: reserve an element. The only place a pop waits. */
    const eos_status_t wait = eos_osal_sem_take(&q->items, timeout_ms);
    if ((wait != EOS_OK) && (wait != EOS_ERR_TIMEOUT)) {
        return EOS_ERR_INTERNAL;
    }
    const bool have_unit = (wait == EOS_OK);

    /* Step 2: under the lock, decide and (if allowed) remove.
     *
     *  open:   only a unit entitles us to an element. Without one we must not touch the
     *          queue even if count > 0: those elements are reserved by threads that do hold
     *          units, and taking one would leave such a thread with a unit and no element.
     *  closed: units no longer carry that meaning (the wake-up unit is indistinguishable
     *          from the others), so `count` decides. This is what lets the remaining
     *          elements be drained after close, by any thread, in FIFO order. */
    queue_lock(q);
    const bool closed = q->closed;
    const bool take = closed ? (q->count > 0u) : have_unit;
    if (take) {
        assert(q->count > 0u); /* open: guaranteed by the reservation; closed: just checked */
        memcpy(elem, &q->storage[q->head * q->elem_size], q->elem_size);
        q->head = next_slot(q, q->head);
        q->count--;
    }
    queue_unlock(q);

    /* Step 3: after unlocking, pass on what other threads are waiting for. */
    if (closed) {
        if (have_unit) {
            /* Relay, exactly as in push_common. No unit is given to `spaces` here: after
             * close no push can use a free slot, and not giving keeps units(spaces) bounded. */
            (void)give_unit(&q->items);
        }
        return take ? EOS_OK : EOS_ERR_CLOSED;
    }
    if (!have_unit) {
        return status_if_no_item;
    }
    /* One more free slot for a push. units(spaces) <= capacity - count, +1 if a close()
     * slips in before this give: at most capacity + 1. */
    return give_unit(&q->spaces);
}

eos_status_t eos_threadsafe_queue_push(eos_threadsafe_queue_t *q, const void *elem,
                                       uint32_t timeout_ms)
{
    return push_common(q, elem, timeout_ms, EOS_ERR_TIMEOUT);
}

eos_status_t eos_threadsafe_queue_try_push(eos_threadsafe_queue_t *q, const void *elem)
{
    return push_common(q, elem, EOS_OSAL_NO_WAIT, EOS_ERR_FULL);
}

eos_status_t eos_threadsafe_queue_pop(eos_threadsafe_queue_t *q, void *elem, uint32_t timeout_ms)
{
    return pop_common(q, elem, timeout_ms, EOS_ERR_TIMEOUT);
}

eos_status_t eos_threadsafe_queue_try_pop(eos_threadsafe_queue_t *q, void *elem)
{
    return pop_common(q, elem, EOS_OSAL_NO_WAIT, EOS_ERR_EMPTY);
}

eos_status_t eos_threadsafe_queue_close(eos_threadsafe_queue_t *q)
{
    if (q == NULL) {
        return EOS_ERR_ARG;
    }
    queue_lock(q);
    const bool was_closed = q->closed;
    q->closed = true;
    queue_unlock(q);

    if (was_closed) {
        return EOS_OK; /* the wake-up units are already circulating; adding more could overflow */
    }
    /* Start both relays. Given after unlocking so that the thread each one wakes can take the
     * lock at once. A thread that was between its semaphore take and the lock sees `closed`
     * when it gets the lock; a thread still blocked is woken by the unit. Either way it
     * learns about the close - there is no window in which a waiter can be missed. */
    const eos_status_t st_items = give_unit(&q->items);
    const eos_status_t st_spaces = give_unit(&q->spaces);
    return (st_items != EOS_OK) ? st_items : st_spaces;
}

size_t eos_threadsafe_queue_count(eos_threadsafe_queue_t *q)
{
    if (q == NULL) {
        return 0u;
    }
    queue_lock(q);
    const size_t count = q->count;
    queue_unlock(q);
    return count;
}

size_t eos_threadsafe_queue_capacity(const eos_threadsafe_queue_t *q)
{
    return (q == NULL) ? 0u : q->capacity; /* written once by init, read-only afterwards */
}

bool eos_threadsafe_queue_is_closed(eos_threadsafe_queue_t *q)
{
    if (q == NULL) {
        return false;
    }
    queue_lock(q);
    const bool closed = q->closed;
    queue_unlock(q);
    return closed;
}

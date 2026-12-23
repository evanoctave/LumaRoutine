#include "eos/ringbuf.h"

#include <string.h>

#include "eos/compiler.h"

/*
 * Index access.
 *
 * Each index has one writer: the producer owns `head`, the consumer owns `tail`. Three kinds of
 * access follow from that, and naming them keeps the reasoning visible at every call site:
 *
 *   load_own()   read the index this context itself writes. Nobody else changes it, so no
 *                ordering is needed.
 *   load_peer()  read the index the other context writes. Everything the other side did before
 *                it published that value (the bytes it copied into the storage) must be visible
 *                to us afterwards: an "acquire" load.
 *   publish()    write our own index, after the bytes it covers are in place: a "release" store.
 *
 * In the default build the indices are `volatile size_t` and all three are plain loads and
 * stores. `volatile` alone is not enough: it orders volatile accesses only against each other,
 * so the compiler could still move the memcpy into the storage (not volatile) past the index
 * store that publishes it. atomic_signal_fence() forbids that. It is a compiler barrier with
 * acquire/release meaning that emits no instruction - all that is needed when the two sides
 * share one core. In the atomic build the three map onto C11 atomics, which also make the order
 * hold between cores.
 */
#if EOS_RINGBUF_ATOMIC

static inline size_t load_own(const eos_ringbuf_index_t *index)
{
    return atomic_load_explicit(index, memory_order_relaxed);
}

static inline size_t load_peer(const eos_ringbuf_index_t *index)
{
    return atomic_load_explicit(index, memory_order_acquire);
}

static inline void publish(eos_ringbuf_index_t *index, size_t value)
{
    atomic_store_explicit(index, value, memory_order_release);
}

#else

#include <stdatomic.h> /* only for atomic_signal_fence(); the indices stay volatile */

static inline size_t load_own(const eos_ringbuf_index_t *index)
{
    return *index;
}

static inline size_t load_peer(const eos_ringbuf_index_t *index)
{
    size_t value = *index;

    atomic_signal_fence(memory_order_acquire); /* storage accesses stay after this load */
    return value;
}

static inline void publish(eos_ringbuf_index_t *index, size_t value)
{
    atomic_signal_fence(memory_order_release); /* storage accesses stay before this store */
    *index = value;
}

#endif

/*
 * A control block that was never initialised but lives in static storage is all zeroes. Checking
 * the storage pointer turns "interrupt fired before init" into a refused call instead of a write
 * through a NULL pointer. (It cannot detect an uninitialised block on the stack.)
 */
static inline bool is_usable(const eos_ringbuf_t *rb)
{
    return (rb != NULL) && (rb->storage != NULL);
}

static inline size_t capacity_of(const eos_ringbuf_t *rb)
{
    return rb->mask + 1u;
}

/*
 * Copy `len` bytes into the storage starting at free-running index `index`. The data may run off
 * the end of the array and continue at its start, hence at most two memcpy calls. The caller has
 * checked that `len` does not exceed the capacity.
 */
static void copy_in(eos_ringbuf_t *rb, size_t index, const uint8_t *src, size_t len)
{
    size_t offset = index & rb->mask;
    size_t first = EOS_MIN(len, capacity_of(rb) - offset);

    memcpy(rb->storage + offset, src, first);
    memcpy(rb->storage, src + first, len - first);
}

/* Mirror image of copy_in(): copy `len` bytes out of the storage starting at `index`. */
static void copy_out(const eos_ringbuf_t *rb, size_t index, uint8_t *dst, size_t len)
{
    size_t offset = index & rb->mask;
    size_t first = EOS_MIN(len, capacity_of(rb) - offset);

    memcpy(dst, rb->storage + offset, first);
    memcpy(dst + first, rb->storage, len - first);
}

/* ---- lifecycle ---------------------------------------------------------------------------- */

eos_status_t eos_ringbuf_init(eos_ringbuf_t *rb, uint8_t *storage, size_t capacity)
{
    if ((rb == NULL) || (storage == NULL) || !EOS_IS_POW2(capacity)) {
        return EOS_ERR_ARG;
    }
    rb->storage = storage;
    rb->mask = capacity - 1u;
    rb->overwrite = false;
    publish(&rb->head, 0u);
    publish(&rb->tail, 0u);
    return EOS_OK;
}

eos_status_t eos_ringbuf_reset(eos_ringbuf_t *rb)
{
    if (!is_usable(rb)) {
        return EOS_ERR_ARG;
    }
    publish(&rb->head, 0u);
    publish(&rb->tail, 0u);
    return EOS_OK;
}

eos_status_t eos_ringbuf_set_overwrite(eos_ringbuf_t *rb, bool enable)
{
    if (!is_usable(rb)) {
        return EOS_ERR_ARG;
    }
    rb->overwrite = enable;
    return EOS_OK;
}

/* ---- one byte at a time ------------------------------------------------------------------- */

eos_status_t eos_ringbuf_put(eos_ringbuf_t *rb, uint8_t byte)
{
    if (!is_usable(rb)) {
        return EOS_ERR_ARG;
    }
    size_t head = load_own(&rb->head);
    size_t tail = load_peer(&rb->tail);

    if ((head - tail) > rb->mask) {        /* used == capacity */
        if (!rb->overwrite) {
            return EOS_ERR_FULL;
        }
        publish(&rb->tail, tail + 1u);     /* give up the oldest byte */
    }
    rb->storage[head & rb->mask] = byte;
    publish(&rb->head, head + 1u);         /* only now can the consumer see the byte */
    return EOS_OK;
}

eos_status_t eos_ringbuf_get(eos_ringbuf_t *rb, uint8_t *byte)
{
    if (!is_usable(rb) || (byte == NULL)) {
        return EOS_ERR_ARG;
    }
    size_t tail = load_own(&rb->tail);
    size_t head = load_peer(&rb->head);

    if (head == tail) {
        return EOS_ERR_EMPTY;
    }
    *byte = rb->storage[tail & rb->mask];
    publish(&rb->tail, tail + 1u);         /* only now may the producer reuse the slot */
    return EOS_OK;
}

/* ---- bulk --------------------------------------------------------------------------------- */

size_t eos_ringbuf_write(eos_ringbuf_t *rb, const void *data, size_t len)
{
    if (!is_usable(rb) || (data == NULL)) {
        return 0u;
    }
    const uint8_t *src = (const uint8_t *)data;
    size_t capacity = capacity_of(rb);
    size_t head = load_own(&rb->head);
    size_t tail = load_peer(&rb->tail);
    size_t space = capacity - (head - tail);
    size_t accepted = len;

    if (len > space) {
        if (!rb->overwrite) {
            len = space;
            accepted = space;
        } else {
            if (len > capacity) {          /* only the newest `capacity` bytes can survive */
                src += len - capacity;
                len = capacity;
            }
            publish(&rb->tail, tail + (len - space));
        }
    }
    copy_in(rb, head, src, len);
    publish(&rb->head, head + len);
    return accepted;
}

size_t eos_ringbuf_read(eos_ringbuf_t *rb, void *out, size_t len)
{
    if (!is_usable(rb) || (out == NULL)) {
        return 0u;
    }
    size_t tail = load_own(&rb->tail);
    size_t head = load_peer(&rb->head);
    size_t count = EOS_MIN(len, head - tail);

    copy_out(rb, tail, (uint8_t *)out, count);
    publish(&rb->tail, tail + count);
    return count;
}

size_t eos_ringbuf_peek(const eos_ringbuf_t *rb, size_t offset, void *out, size_t len)
{
    if (!is_usable(rb) || (out == NULL)) {
        return 0u;
    }
    size_t tail = load_own(&rb->tail);
    size_t head = load_peer(&rb->head);
    size_t used = head - tail;

    if (offset >= used) {
        return 0u;
    }
    size_t count = EOS_MIN(len, used - offset);

    copy_out(rb, tail + offset, (uint8_t *)out, count);
    return count;
}

size_t eos_ringbuf_skip(eos_ringbuf_t *rb, size_t len)
{
    if (!is_usable(rb)) {
        return 0u;
    }
    size_t tail = load_own(&rb->tail);
    size_t head = load_peer(&rb->head);
    size_t count = EOS_MIN(len, head - tail);

    publish(&rb->tail, tail + count);
    return count;
}

/* ---- zero-copy access --------------------------------------------------------------------- */

size_t eos_ringbuf_read_region(const eos_ringbuf_t *rb, const uint8_t **data)
{
    if (data == NULL) {
        return 0u;
    }
    if (!is_usable(rb)) {
        *data = NULL;
        return 0u;
    }
    size_t tail = load_own(&rb->tail);
    size_t head = load_peer(&rb->head);
    size_t offset = tail & rb->mask;

    *data = rb->storage + offset;
    return EOS_MIN(head - tail, capacity_of(rb) - offset);
}

eos_status_t eos_ringbuf_read_commit(eos_ringbuf_t *rb, size_t len)
{
    if (!is_usable(rb)) {
        return EOS_ERR_ARG;
    }
    size_t tail = load_own(&rb->tail);
    size_t head = load_peer(&rb->head);

    if (len > (head - tail)) {
        return EOS_ERR_RANGE;
    }
    publish(&rb->tail, tail + len);
    return EOS_OK;
}

size_t eos_ringbuf_write_region(eos_ringbuf_t *rb, uint8_t **data)
{
    if (data == NULL) {
        return 0u;
    }
    if (!is_usable(rb)) {
        *data = NULL;
        return 0u;
    }
    size_t capacity = capacity_of(rb);
    size_t head = load_own(&rb->head);
    size_t tail = load_peer(&rb->tail);
    size_t offset = head & rb->mask;

    *data = rb->storage + offset;
    return EOS_MIN(capacity - (head - tail), capacity - offset);
}

eos_status_t eos_ringbuf_write_commit(eos_ringbuf_t *rb, size_t len)
{
    if (!is_usable(rb)) {
        return EOS_ERR_ARG;
    }
    size_t head = load_own(&rb->head);
    size_t tail = load_peer(&rb->tail);

    if (len > (capacity_of(rb) - (head - tail))) {
        return EOS_ERR_RANGE;
    }
    publish(&rb->head, head + len);
    return EOS_OK;
}

/* ---- queries ------------------------------------------------------------------------------ */

/*
 * The queries do not know which side is calling, so they treat both indices as the peer's. The
 * two loads are separate statements on purpose: two volatile reads inside one expression would
 * have an unspecified order.
 */
size_t eos_ringbuf_used(const eos_ringbuf_t *rb)
{
    if (!is_usable(rb)) {
        return 0u;
    }
    size_t tail = load_peer(&rb->tail);
    size_t head = load_peer(&rb->head);

    return head - tail;
}

size_t eos_ringbuf_free(const eos_ringbuf_t *rb)
{
    if (!is_usable(rb)) {
        return 0u;
    }
    return capacity_of(rb) - eos_ringbuf_used(rb);
}

size_t eos_ringbuf_capacity(const eos_ringbuf_t *rb)
{
    return is_usable(rb) ? capacity_of(rb) : 0u;
}

bool eos_ringbuf_is_empty(const eos_ringbuf_t *rb)
{
    return eos_ringbuf_used(rb) == 0u;
}

bool eos_ringbuf_is_full(const eos_ringbuf_t *rb)
{
    return eos_ringbuf_free(rb) == 0u;
}

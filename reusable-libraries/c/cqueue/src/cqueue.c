#include "eos/cqueue.h"

#include <string.h>

/*
 * Representation: `front` is the slot of the oldest element and `count` says how many slots,
 * going forward from `front` and wrapping at `capacity`, are occupied. Storing a count (instead
 * of a second index) makes "empty" and "full" trivially distinct and allows any capacity, at the
 * price that every operation writes `count` - which is why this queue needs external locking and
 * eos_ringbuf does not.
 *
 * Slot numbers wrap by comparison rather than with `%`: the capacity is not a power of two in
 * general, and a division per operation is expensive on small cores without a hardware divider.
 */

/* See eos_ringbuf: a zero-filled (static, never initialised) control block is refused. */
static inline bool is_usable(const eos_cqueue_t *q)
{
    return (q != NULL) && (q->storage != NULL);
}

/*
 * Slot that holds the element at queue position `index` (0 = oldest). Every caller guarantees
 * index < capacity. Written as a comparison and a subtraction so that it cannot overflow even
 * when the capacity is close to SIZE_MAX (front + index could).
 */
static size_t slot_at(const eos_cqueue_t *q, size_t index)
{
    size_t slots_until_end = q->capacity - q->front;

    return (index < slots_until_end) ? (q->front + index) : (index - slots_until_end);
}

static size_t slot_after(const eos_cqueue_t *q, size_t slot)
{
    return (slot + 1u == q->capacity) ? 0u : (slot + 1u);
}

static size_t slot_before(const eos_cqueue_t *q, size_t slot)
{
    return (slot == 0u) ? (q->capacity - 1u) : (slot - 1u);
}

static uint8_t *slot_address(const eos_cqueue_t *q, size_t slot)
{
    return q->storage + (slot * q->element_size);
}

/* Remove the oldest element. Requires count > 0. */
static void drop_front(eos_cqueue_t *q)
{
    q->front = slot_after(q, q->front);
    q->count--;
}

/* ---- lifecycle ---------------------------------------------------------------------------- */

eos_status_t eos_cqueue_init(eos_cqueue_t *q, void *storage, size_t element_size,
                             size_t capacity)
{
    if ((q == NULL) || (storage == NULL) || (element_size == 0u) || (capacity == 0u)) {
        return EOS_ERR_ARG;
    }
    if (capacity > (SIZE_MAX / element_size)) {
        return EOS_ERR_OVERFLOW; /* the byte size of the storage is not representable */
    }
    q->storage = (uint8_t *)storage;
    q->element_size = element_size;
    q->capacity = capacity;
    q->front = 0u;
    q->count = 0u;
    q->overwrite = false;
    return EOS_OK;
}

eos_status_t eos_cqueue_clear(eos_cqueue_t *q)
{
    if (!is_usable(q)) {
        return EOS_ERR_ARG;
    }
    q->front = 0u;
    q->count = 0u;
    return EOS_OK;
}

eos_status_t eos_cqueue_set_overwrite(eos_cqueue_t *q, bool enable)
{
    if (!is_usable(q)) {
        return EOS_ERR_ARG;
    }
    q->overwrite = enable;
    return EOS_OK;
}

/* ---- adding ------------------------------------------------------------------------------- */

eos_status_t eos_cqueue_push(eos_cqueue_t *q, const void *element)
{
    if (!is_usable(q) || (element == NULL)) {
        return EOS_ERR_ARG;
    }
    if (q->count == q->capacity) {
        if (!q->overwrite) {
            return EOS_ERR_FULL;
        }
        drop_front(q); /* the oldest element gives up its slot; the new one lands in it */
    }
    memcpy(slot_address(q, slot_at(q, q->count)), element, q->element_size);
    q->count++;
    return EOS_OK;
}

eos_status_t eos_cqueue_push_front(eos_cqueue_t *q, const void *element)
{
    if (!is_usable(q) || (element == NULL)) {
        return EOS_ERR_ARG;
    }
    if (q->count == q->capacity) {
        if (!q->overwrite) {
            return EOS_ERR_FULL;
        }
        /* The element to sacrifice is the oldest one, and it sits exactly where the new front
         * element belongs: replace it in place. */
        memcpy(slot_address(q, q->front), element, q->element_size);
        return EOS_OK;
    }
    q->front = slot_before(q, q->front);
    memcpy(slot_address(q, q->front), element, q->element_size);
    q->count++;
    return EOS_OK;
}

/* ---- removing and inspecting -------------------------------------------------------------- */

eos_status_t eos_cqueue_pop(eos_cqueue_t *q, void *out)
{
    if (!is_usable(q) || (out == NULL)) {
        return EOS_ERR_ARG;
    }
    if (q->count == 0u) {
        return EOS_ERR_EMPTY;
    }
    memcpy(out, slot_address(q, q->front), q->element_size);
    drop_front(q);
    return EOS_OK;
}

eos_status_t eos_cqueue_discard(eos_cqueue_t *q)
{
    if (!is_usable(q)) {
        return EOS_ERR_ARG;
    }
    if (q->count == 0u) {
        return EOS_ERR_EMPTY;
    }
    drop_front(q);
    return EOS_OK;
}

eos_status_t eos_cqueue_peek(const eos_cqueue_t *q, void *out)
{
    if (!is_usable(q) || (out == NULL)) {
        return EOS_ERR_ARG;
    }
    if (q->count == 0u) {
        return EOS_ERR_EMPTY;
    }
    memcpy(out, slot_address(q, q->front), q->element_size);
    return EOS_OK;
}

eos_status_t eos_cqueue_peek_at(const eos_cqueue_t *q, size_t index, void *out)
{
    if (!is_usable(q) || (out == NULL)) {
        return EOS_ERR_ARG;
    }
    if (index >= q->count) {
        return EOS_ERR_RANGE;
    }
    memcpy(out, slot_address(q, slot_at(q, index)), q->element_size);
    return EOS_OK;
}

size_t eos_cqueue_foreach(const eos_cqueue_t *q, eos_cqueue_visit_fn visit, void *context)
{
    if (!is_usable(q) || (visit == NULL)) {
        return 0u;
    }
    for (size_t index = 0u; index < q->count; index++) {
        if (!visit(slot_address(q, slot_at(q, index)), index, context)) {
            return index + 1u;
        }
    }
    return q->count;
}

/* ---- queries ------------------------------------------------------------------------------ */

size_t eos_cqueue_count(const eos_cqueue_t *q)
{
    return is_usable(q) ? q->count : 0u;
}

size_t eos_cqueue_capacity(const eos_cqueue_t *q)
{
    return is_usable(q) ? q->capacity : 0u;
}

size_t eos_cqueue_element_size(const eos_cqueue_t *q)
{
    return is_usable(q) ? q->element_size : 0u;
}

bool eos_cqueue_is_empty(const eos_cqueue_t *q)
{
    return eos_cqueue_count(q) == 0u;
}

bool eos_cqueue_is_full(const eos_cqueue_t *q)
{
    return eos_cqueue_count(q) == eos_cqueue_capacity(q);
}

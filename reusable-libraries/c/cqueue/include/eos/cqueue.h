/**
 * @file cqueue.h
 * @brief Fixed-capacity FIFO queue of fixed-size elements over caller-supplied storage.
 *
 * Where eos_ringbuf moves a stream of bytes, eos_cqueue moves *items*: events, commands, sensor
 * samples, messages - any type whose size is known when the queue is initialised. Elements are
 * copied in and out with `memcpy`, so the queue never holds pointers into the caller's data and
 * the caller's variables can go out of scope as soon as a call returns.
 *
 * @code
 *     typedef struct { uint8_t kind; uint16_t value; } event_t;
 *
 *     static event_t storage[8];                      // 8 slots, correctly aligned for event_t
 *     static eos_cqueue_t queue;
 *
 *     eos_cqueue_init(&queue, storage, sizeof storage[0], EOS_ARRAY_LEN(storage));
 *     eos_cqueue_push(&queue, &(event_t){ .kind = 1, .value = 42 });
 *     event_t ev;
 *     while (eos_cqueue_pop(&queue, &ev) == EOS_OK) { handle(&ev); }
 * @endcode
 *
 * NOT thread-safe and NOT interrupt-safe by itself: every operation reads and writes the same
 * two fields (`front`, `count`). If more than one context touches a queue, the caller wraps
 * every call in a critical section (firmware) or a mutex (host). The README shows both.
 *
 * Needs only `<stddef.h>`, `<stdint.h>`, `<stdbool.h>` and `memcpy` from `<string.h>`.
 * No dynamic allocation. No function here ever blocks.
 */
#ifndef EOS_CQUEUE_H
#define EOS_CQUEUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "eos/status.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Queue control block. Caller-owned; initialise with eos_cqueue_init().
 *
 * The fields are public so the object can live in static storage or on the stack, but treat
 * them as private: use the functions below.
 */
typedef struct eos_cqueue {
    uint8_t *storage;    /**< Caller-supplied array of `capacity * element_size` bytes. */
    size_t element_size; /**< Size of one element in bytes. */
    size_t capacity;     /**< Number of element slots. */
    size_t front;        /**< Slot number of the oldest element (0..capacity-1). */
    size_t count;        /**< Number of elements currently stored (0..capacity). */
    bool overwrite;      /**< Overwrite-oldest mode, see eos_cqueue_set_overwrite(). */
} eos_cqueue_t;

/**
 * @brief Callback for eos_cqueue_foreach().
 *
 * @param element  pointer to the element *inside the queue's storage* (no copy is made). It is
 *                 valid only during the call. It is suitably aligned for the element type only
 *                 if the storage is (declare the storage as an array of the element type).
 * @param index    position in the queue: 0 is the oldest element.
 * @param context  the pointer given to eos_cqueue_foreach().
 * @return true to continue with the next element, false to stop.
 *
 * The callback must not call any function that modifies the queue it is iterating.
 */
typedef bool (*eos_cqueue_visit_fn)(const void *element, size_t index, void *context);

/* ---- lifecycle ---------------------------------------------------------------------------- */

/**
 * @brief Initialise a queue over @p storage. The queue starts empty, overwrite mode off.
 *
 * @param q             control block to initialise.
 * @param storage       memory for the elements, at least `element_size * capacity` bytes, that
 *                      outlives @p q. The idiomatic choice is an array of the element type:
 *                      `T storage[N]` with `element_size = sizeof storage[0]`, `capacity = N`.
 * @param element_size  size of one element in bytes; must not be 0.
 * @param capacity      number of elements the queue can hold; must not be 0. Any value is
 *                      allowed (no power-of-two requirement).
 * @retval EOS_OK            initialised.
 * @retval EOS_ERR_ARG       @p q or @p storage is NULL, or @p element_size or @p capacity is 0.
 * @retval EOS_ERR_OVERFLOW  `element_size * capacity` does not fit in a `size_t`.
 *
 * Complexity O(1). The storage contents are not touched.
 */
eos_status_t eos_cqueue_init(eos_cqueue_t *q, void *storage, size_t element_size,
                             size_t capacity);

/**
 * @brief Remove every element. The overwrite setting is kept.
 * @retval EOS_OK       queue is now empty.
 * @retval EOS_ERR_ARG  @p q is NULL or not initialised.
 *
 * Complexity O(1) (the storage is not erased).
 */
eos_status_t eos_cqueue_clear(eos_cqueue_t *q);

/**
 * @brief Enable or disable overwrite-oldest mode.
 *
 * With the mode on, eos_cqueue_push() and eos_cqueue_push_front() never fail with
 * ::EOS_ERR_FULL: on a full queue they sacrifice the oldest element. The queue then always
 * holds the most recent `capacity` elements (a "last N samples" history).
 *
 * @retval EOS_OK       mode set.
 * @retval EOS_ERR_ARG  @p q is NULL or not initialised.
 *
 * Complexity O(1).
 */
eos_status_t eos_cqueue_set_overwrite(eos_cqueue_t *q, bool enable);

/* ---- adding ------------------------------------------------------------------------------- */

/**
 * @brief Append a copy of @p *element at the back (it becomes the newest element).
 *
 * @param element  pointer to `element_size` bytes to copy. Must not point into the queue's own
 *                 storage.
 * @retval EOS_OK        stored. In overwrite mode on a full queue the oldest element was
 *                       discarded to make room.
 * @retval EOS_ERR_FULL  queue full and overwrite mode off; nothing changed.
 * @retval EOS_ERR_ARG   @p q is NULL or not initialised, or @p element is NULL.
 *
 * Complexity O(element_size). Never blocks. Callable from an interrupt handler only under the
 * protection described in the file comment.
 */
eos_status_t eos_cqueue_push(eos_cqueue_t *q, const void *element);

/**
 * @brief Insert a copy of @p *element at the FRONT, so that it is the next one popped.
 *
 * For urgent items that must overtake everything already queued (a fault event, a "stop"
 * command). Several push_front calls come out in reverse order of insertion (last in, first
 * out), like a stack on top of the queue.
 *
 * @param element  pointer to `element_size` bytes to copy. Must not point into the queue's own
 *                 storage.
 * @retval EOS_OK        stored. In overwrite mode on a full queue the element *replaced* the
 *                       oldest element (the one that was at the front); the count is unchanged.
 * @retval EOS_ERR_FULL  queue full and overwrite mode off; nothing changed.
 * @retval EOS_ERR_ARG   @p q is NULL or not initialised, or @p element is NULL.
 *
 * Complexity O(element_size). Never blocks. Interrupt use: as eos_cqueue_push().
 */
eos_status_t eos_cqueue_push_front(eos_cqueue_t *q, const void *element);

/* ---- removing and inspecting -------------------------------------------------------------- */

/**
 * @brief Remove the oldest element and copy it to @p *out.
 * @param[out] out  receives `element_size` bytes; untouched on error.
 * @retval EOS_OK         @p *out holds the element, which is no longer in the queue.
 * @retval EOS_ERR_EMPTY  queue empty.
 * @retval EOS_ERR_ARG    @p q is NULL or not initialised, or @p out is NULL.
 *
 * Complexity O(element_size). Never blocks. Interrupt use: as eos_cqueue_push().
 */
eos_status_t eos_cqueue_pop(eos_cqueue_t *q, void *out);

/**
 * @brief Remove the oldest element without copying it anywhere.
 *
 * Pairs with eos_cqueue_peek(): look at the front element, try to process it, and discard it
 * only once processing succeeded.
 *
 * @retval EOS_OK         element removed.
 * @retval EOS_ERR_EMPTY  queue empty.
 * @retval EOS_ERR_ARG    @p q is NULL or not initialised.
 *
 * Complexity O(1). Never blocks. Interrupt use: as eos_cqueue_push().
 */
eos_status_t eos_cqueue_discard(eos_cqueue_t *q);

/**
 * @brief Copy the oldest element to @p *out without removing it.
 * @retval EOS_OK         @p *out holds a copy of the element eos_cqueue_pop() would return.
 * @retval EOS_ERR_EMPTY  queue empty.
 * @retval EOS_ERR_ARG    @p q is NULL or not initialised, or @p out is NULL.
 *
 * Complexity O(element_size). Never blocks.
 */
eos_status_t eos_cqueue_peek(const eos_cqueue_t *q, void *out);

/**
 * @brief Copy the element at position @p index to @p *out without removing it.
 * @param index  0 is the oldest element, `eos_cqueue_count() - 1` the newest.
 * @retval EOS_OK         @p *out holds a copy of the element.
 * @retval EOS_ERR_RANGE  @p index is not below eos_cqueue_count() (always the case when the
 *                        queue is empty).
 * @retval EOS_ERR_ARG    @p q is NULL or not initialised, or @p out is NULL.
 *
 * Complexity O(element_size) - random access is as cheap as access to the front. Never blocks.
 */
eos_status_t eos_cqueue_peek_at(const eos_cqueue_t *q, size_t index, void *out);

/**
 * @brief Call @p visit for each element, oldest first, until it returns false or the elements
 *        run out.
 * @param context  passed through to @p visit unchanged; may be NULL.
 * @return number of elements visited, counting the one on which @p visit returned false;
 *         0 when the queue is empty, or @p q is NULL or not initialised, or @p visit is NULL.
 *
 * Complexity O(count) calls. Never blocks by itself.
 */
size_t eos_cqueue_foreach(const eos_cqueue_t *q, eos_cqueue_visit_fn visit, void *context);

/* ---- queries ------------------------------------------------------------------------------ */

/** @brief Number of elements stored. 0 when @p q is NULL or not initialised. O(1). */
size_t eos_cqueue_count(const eos_cqueue_t *q);

/** @brief Maximum number of elements. 0 when @p q is NULL or not initialised. O(1). */
size_t eos_cqueue_capacity(const eos_cqueue_t *q);

/** @brief Size of one element in bytes. 0 when @p q is NULL or not initialised. O(1). */
size_t eos_cqueue_element_size(const eos_cqueue_t *q);

/** @brief True when there is nothing to pop (also for a NULL or uninitialised @p q). O(1). */
bool eos_cqueue_is_empty(const eos_cqueue_t *q);

/**
 * @brief True when the queue holds `capacity` elements (also for a NULL or uninitialised
 *        @p q, which cannot accept anything). O(1).
 *
 * In overwrite mode a full queue still accepts pushes; "full" then only means that the next
 * push costs the oldest element.
 */
bool eos_cqueue_is_full(const eos_cqueue_t *q);

#ifdef __cplusplus
}
#endif

#endif /* EOS_CQUEUE_H */

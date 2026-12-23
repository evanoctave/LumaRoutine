/**
 * @file threadsafe_queue.h
 * @brief Bounded blocking FIFO queue of fixed-size elements for any number of producer and
 *        consumer threads, with timeouts and an orderly shutdown (close).
 *
 * Elements are copied in and out by value (`elem_size` bytes each). The caller supplies the
 * storage; nothing is allocated. Built only on eos/osal.h (one mutex, two counting
 * semaphores), so it runs wherever an OSAL port with threads exists.
 *
 * Life cycle of a queue:
 * @code
 *   init  ->  push/pop (open)  ->  close  ->  pop until EOS_ERR_CLOSED (drain)  ->  destroy
 * @endcode
 *
 * After close():
 *  - every push fails with #EOS_ERR_CLOSED, including pushes that were blocked on a full queue;
 *  - pops keep returning the elements that were already queued, in order;
 *  - once the queue is empty every pop returns #EOS_ERR_CLOSED, including pops that were
 *    blocked on the empty queue.
 * A consumer loop is therefore simply `while (pop(...) == EOS_OK) { ... }`.
 *
 * Not for interrupt handlers: every operation takes a mutex.
 */
#ifndef EOS_THREADSAFE_QUEUE_H
#define EOS_THREADSAFE_QUEUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "eos/osal.h"
#include "eos/status.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Queue object. Caller-owned; initialise with eos_threadsafe_queue_init(), then do not copy
 * or move it. Treat the members as private.
 */
typedef struct eos_threadsafe_queue {
    eos_osal_mutex_t lock;  /**< protects storage contents, head, tail, count and closed */
    eos_osal_sem_t items;   /**< units: elements a pop may take (+1 wake-up unit once closed) */
    eos_osal_sem_t spaces;  /**< units: free slots a push may fill (+1 wake-up unit once closed) */
    unsigned char *storage; /**< capacity * elem_size bytes supplied by the caller */
    size_t elem_size;       /**< bytes per element */
    size_t capacity;        /**< number of elements the storage holds */
    size_t head;            /**< slot of the oldest element */
    size_t tail;            /**< slot the next push fills */
    size_t count;           /**< elements currently stored */
    bool closed;
} eos_threadsafe_queue_t;

/**
 * @brief Initialise an empty, open queue on caller-supplied storage.
 * @param q            queue object.
 * @param storage      buffer that holds the elements; must outlive the queue. No alignment
 *                     requirement (elements are copied bytewise).
 * @param storage_size size of @p storage in bytes: a non-zero multiple of @p elem_size. The
 *                     capacity is `storage_size / elem_size` elements.
 * @param elem_size    size of one element in bytes, at least 1.
 * @retval EOS_OK        ready.
 * @retval EOS_ERR_ARG   NULL pointer, zero size, @p storage_size not a multiple of
 *                       @p elem_size, or a capacity above 4294967294 (0xFFFFFFFE) elements.
 * @retval EOS_ERR_NOMEM the OS could not create the mutex or the semaphores.
 * @note O(1). Does not block. Must not race with any other call on @p q.
 */
eos_status_t eos_threadsafe_queue_init(eos_threadsafe_queue_t *q, void *storage,
                                       size_t storage_size, size_t elem_size);

/**
 * @brief Release the OS objects of a queue.
 * @retval EOS_OK      destroyed.
 * @retval EOS_ERR_ARG @p q is NULL.
 * @note The caller must guarantee that no thread is inside, or will enter, any other call on
 *       @p q: close the queue, join the threads that use it, then destroy it.
 */
eos_status_t eos_threadsafe_queue_destroy(eos_threadsafe_queue_t *q);

/**
 * @brief Append a copy of one element, waiting up to @p timeout_ms for a free slot.
 * @param q          queue.
 * @param elem       element to copy in (`elem_size` bytes).
 * @param timeout_ms ::EOS_OSAL_NO_WAIT, ::EOS_OSAL_WAIT_FOREVER or milliseconds.
 * @retval EOS_OK          the element is in the queue.
 * @retval EOS_ERR_TIMEOUT the queue stayed full for the whole timeout; nothing was added.
 * @retval EOS_ERR_CLOSED  the queue is closed; nothing was added.
 * @retval EOS_ERR_ARG     @p q or @p elem is NULL.
 * @note O(elem_size). May block up to the timeout. Any number of threads may call it
 *       concurrently with any other queue function except init and destroy. Not ISR-safe.
 */
eos_status_t eos_threadsafe_queue_push(eos_threadsafe_queue_t *q, const void *elem,
                                       uint32_t timeout_ms);

/**
 * @brief Append a copy of one element only if that is possible without waiting for space.
 * @retval EOS_OK         the element is in the queue.
 * @retval EOS_ERR_FULL   no free slot right now; nothing was added.
 * @retval EOS_ERR_CLOSED the queue is closed; nothing was added.
 * @retval EOS_ERR_ARG    @p q or @p elem is NULL.
 * @note O(elem_size). Never waits for space (it does take the short internal lock). While a
 *       pop is in progress on another thread the result may be #EOS_ERR_FULL although the
 *       slot is about to become free. Not ISR-safe.
 */
eos_status_t eos_threadsafe_queue_try_push(eos_threadsafe_queue_t *q, const void *elem);

/**
 * @brief Remove the oldest element, waiting up to @p timeout_ms for one to arrive.
 * @param q          queue.
 * @param elem       receives the element (`elem_size` bytes); unchanged unless EOS_OK.
 * @param timeout_ms ::EOS_OSAL_NO_WAIT, ::EOS_OSAL_WAIT_FOREVER or milliseconds.
 * @retval EOS_OK          @p elem holds the element.
 * @retval EOS_ERR_TIMEOUT the queue stayed empty for the whole timeout (and is still open).
 * @retval EOS_ERR_CLOSED  the queue is closed and empty: no element will ever arrive.
 * @retval EOS_ERR_ARG     @p q or @p elem is NULL.
 * @note O(elem_size). May block up to the timeout. Any number of threads may call it
 *       concurrently with any other queue function except init and destroy. Not ISR-safe.
 */
eos_status_t eos_threadsafe_queue_pop(eos_threadsafe_queue_t *q, void *elem,
                                      uint32_t timeout_ms);

/**
 * @brief Remove the oldest element only if one is available without waiting.
 * @retval EOS_OK         @p elem holds the element.
 * @retval EOS_ERR_EMPTY  nothing available right now (and the queue is still open).
 * @retval EOS_ERR_CLOSED the queue is closed and empty.
 * @retval EOS_ERR_ARG    @p q or @p elem is NULL.
 * @note O(elem_size). Never waits for data. While a push is in progress on another thread
 *       the result may be #EOS_ERR_EMPTY although the element is about to appear. Not ISR-safe.
 */
eos_status_t eos_threadsafe_queue_try_pop(eos_threadsafe_queue_t *q, void *elem);

/**
 * @brief Close the queue: refuse further pushes, wake every blocked thread, keep the queued
 *        elements available to pop.
 * @retval EOS_OK      closed (also when it already was: closing twice is harmless).
 * @retval EOS_ERR_ARG @p q is NULL.
 * @note O(1) here; each blocked thread then wakes the next one. Does not wait for the blocked
 *       threads to return. May be called from any thread, concurrently with pushes and pops.
 *       A queue cannot be reopened. Not ISR-safe.
 */
eos_status_t eos_threadsafe_queue_close(eos_threadsafe_queue_t *q);

/**
 * @brief Number of elements stored at the moment of the call (0 when @p q is NULL).
 * @note O(1). A snapshot: with other threads active it may be out of date on return.
 */
size_t eos_threadsafe_queue_count(eos_threadsafe_queue_t *q);

/**
 * @brief Capacity in elements fixed at init (0 when @p q is NULL).
 */
size_t eos_threadsafe_queue_capacity(const eos_threadsafe_queue_t *q);

/**
 * @brief Whether close() has been called (false when @p q is NULL).
 */
bool eos_threadsafe_queue_is_closed(eos_threadsafe_queue_t *q);

#ifdef __cplusplus
}
#endif

#endif /* EOS_THREADSAFE_QUEUE_H */

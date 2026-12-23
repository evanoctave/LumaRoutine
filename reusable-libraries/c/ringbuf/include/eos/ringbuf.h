/**
 * @file ringbuf.h
 * @brief Byte ring buffer (FIFO) over caller-supplied storage.
 *
 * The capacity is a power of two and the two indices are *free-running*: they count every byte
 * ever written (`head`) and every byte ever read (`tail`) and are never reduced modulo the
 * capacity. They wrap only when the `size_t` itself overflows, which unsigned arithmetic handles
 * for free:
 *
 * @code
 *     used     = head - tail              (correct even after head has wrapped past SIZE_MAX)
 *     position = index & (capacity - 1)   (where a byte lives in the storage array)
 * @endcode
 *
 * Consequences: every byte of the storage is usable (no wasted slot), "empty" and "full" are
 * unambiguous (`used == 0`, `used == capacity`), and each index has exactly one writer - the
 * property that makes the buffer usable between one producer context and one consumer context
 * without a lock. The README explains the design and compares it with the alternatives.
 *
 * Roles. The *producer* is the one context that calls put / write / write_region / write_commit.
 * The *consumer* is the one context that calls get / read / peek / skip / read_region /
 * read_commit. See "Concurrency" on each function and the README for the exact contract.
 *
 * Build option ::EOS_RINGBUF_ATOMIC selects how the indices are stored.
 *
 * Needs only `<stddef.h>`, `<stdint.h>`, `<stdbool.h>`, `<stdatomic.h>` (a compiler barrier in
 * the default build, atomic indices in the other) and `memcpy` from `<string.h>`. No dynamic
 * allocation. No function here ever blocks.
 */
#ifndef EOS_RINGBUF_H
#define EOS_RINGBUF_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "eos/status.h"

/**
 * @def EOS_RINGBUF_ATOMIC
 * @brief Build option: 0 (default) or 1. Selects the type of the two indices.
 *
 * - 0: `volatile size_t`. Correct for one producer and one consumer that share ONE core and
 *   interleave by interruption (interrupt handler and main loop, or two tasks on a single-core
 *   RTOS), on targets where a `size_t` load or store is a single instruction.
 * - 1: C11 `atomic_size_t` with acquire/release ordering. Required when the producer and the
 *   consumer can run at the same time on different cores (threads on a host, multi-core MCUs).
 *
 * The option changes the layout of ::eos_ringbuf_t, so the library and every file that includes
 * this header must be compiled with the same value. The CMake target does that for you: set
 * `-DEOS_RINGBUF_ATOMIC=ON` when configuring and the definition propagates to all dependants.
 */
#ifndef EOS_RINGBUF_ATOMIC
#define EOS_RINGBUF_ATOMIC 0
#endif

#if EOS_RINGBUF_ATOMIC
#ifdef __cplusplus
#include <atomic>
/** Index type (C++ view of the atomic build; same representation as C's `atomic_size_t`). */
typedef std::atomic<size_t> eos_ringbuf_index_t;
#else
#include <stdatomic.h>
/** Index type: lock-free atomic counter (atomic build). */
typedef atomic_size_t eos_ringbuf_index_t;
#endif
#else
/**
 * Index type: `volatile` so that every read in the source is exactly one load and every write
 * exactly one store - the compiler may neither cache an index across an interrupt nor read it
 * twice within one operation.
 */
typedef volatile size_t eos_ringbuf_index_t;
#endif

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Ring buffer control block. Caller-owned; initialise with eos_ringbuf_init().
 *
 * The fields are public so the object can live in static storage or on the stack, but treat
 * them as private: use the functions below.
 */
typedef struct eos_ringbuf {
    uint8_t *storage;         /**< Caller-supplied array of `mask + 1` bytes. Never freed here. */
    size_t mask;              /**< Capacity minus one. Capacity is a power of two. */
    eos_ringbuf_index_t head; /**< Bytes ever written. Written only by the producer. */
    eos_ringbuf_index_t tail; /**< Bytes ever read. Written only by the consumer. */
    bool overwrite;           /**< Overwrite-oldest mode, see eos_ringbuf_set_overwrite(). */
} eos_ringbuf_t;

/* ---- lifecycle ---------------------------------------------------------------------------- */

/**
 * @brief Initialise a ring buffer over @p storage. The buffer starts empty, overwrite mode off.
 *
 * @param rb        control block to initialise.
 * @param storage   array of @p capacity bytes that outlives @p rb. Its contents are not touched.
 * @param capacity  number of bytes in @p storage. Must be a power of two (1, 2, 4, ...).
 * @retval EOS_OK       initialised.
 * @retval EOS_ERR_ARG  @p rb or @p storage is NULL, or @p capacity is 0 or not a power of two.
 *
 * Complexity O(1). Concurrency: must complete before any other context uses @p rb.
 */
eos_status_t eos_ringbuf_init(eos_ringbuf_t *rb, uint8_t *storage, size_t capacity);

/**
 * @brief Discard all content and return both indices to zero, so that the whole storage is one
 *        contiguous writable region again. The overwrite setting is kept.
 * @retval EOS_OK       buffer is now empty.
 * @retval EOS_ERR_ARG  @p rb is NULL or not initialised.
 *
 * Complexity O(1). Concurrency: NOT safe while another context uses @p rb - it writes both
 * indices. A consumer that only wants to throw away pending input can call
 * `eos_ringbuf_skip(rb, SIZE_MAX)` instead, which is safe against a running producer.
 */
eos_status_t eos_ringbuf_reset(eos_ringbuf_t *rb);

/**
 * @brief Enable or disable overwrite-oldest mode.
 *
 * With the mode on, eos_ringbuf_put() and eos_ringbuf_write() never refuse data: when the buffer
 * is full they discard the oldest bytes to make room, so the buffer always holds the most recent
 * `capacity` bytes (a "history" or "black box" buffer).
 *
 * @retval EOS_OK       mode set.
 * @retval EOS_ERR_ARG  @p rb is NULL or not initialised.
 *
 * Complexity O(1). Concurrency: in this mode the producer also moves `tail`, so the
 * one-producer/one-consumer guarantee no longer holds. Use overwrite mode from a single context,
 * or protect every call with a critical section or a mutex.
 */
eos_status_t eos_ringbuf_set_overwrite(eos_ringbuf_t *rb, bool enable);

/* ---- one byte at a time ------------------------------------------------------------------- */

/**
 * @brief Append one byte.
 * @retval EOS_OK        stored.
 * @retval EOS_ERR_FULL  buffer full and overwrite mode off; nothing changed.
 * @retval EOS_ERR_ARG   @p rb is NULL or not initialised.
 *
 * Complexity O(1). Never blocks. Safe in an interrupt handler. Concurrency: producer only.
 */
eos_status_t eos_ringbuf_put(eos_ringbuf_t *rb, uint8_t byte);

/**
 * @brief Remove the oldest byte.
 * @param[out] byte  receives the byte; untouched on error.
 * @retval EOS_OK         @p *byte holds the oldest byte, which is now consumed.
 * @retval EOS_ERR_EMPTY  buffer empty.
 * @retval EOS_ERR_ARG    @p rb is NULL or not initialised, or @p byte is NULL.
 *
 * Complexity O(1). Never blocks. Safe in an interrupt handler. Concurrency: consumer only.
 */
eos_status_t eos_ringbuf_get(eos_ringbuf_t *rb, uint8_t *byte);

/* ---- bulk --------------------------------------------------------------------------------- */

/**
 * @brief Append up to @p len bytes.
 *
 * Normal mode: stores as many bytes as fit and returns that number (possibly 0).
 * Overwrite mode: always returns @p len; if the data does not fit, the oldest bytes are
 * discarded, and if @p len exceeds the capacity only the last `capacity` bytes of @p data are
 * kept.
 *
 * @return number of bytes accepted; 0 when @p rb is NULL or not initialised or @p data is NULL.
 *
 * Complexity O(len) (at most two `memcpy` calls). Never blocks. Safe in an interrupt handler,
 * but mind the copy time for large @p len. Concurrency: producer only.
 */
size_t eos_ringbuf_write(eos_ringbuf_t *rb, const void *data, size_t len);

/**
 * @brief Remove up to @p len of the oldest bytes into @p out.
 * @return number of bytes copied and consumed (0 when empty, or when an argument is NULL or
 *         @p rb is not initialised).
 *
 * Complexity O(len). Never blocks. Safe in an interrupt handler. Concurrency: consumer only.
 */
size_t eos_ringbuf_read(eos_ringbuf_t *rb, void *out, size_t len);

/**
 * @brief Copy bytes out without consuming them.
 *
 * Copies up to @p len bytes starting @p offset bytes after the oldest unread byte
 * (`offset == 0` is the byte eos_ringbuf_get() would return next). A frame parser uses this to
 * look at a header before deciding whether the whole frame has arrived.
 *
 * @return number of bytes copied; 0 when @p offset is at or beyond eos_ringbuf_used(), or when
 *         an argument is NULL or @p rb is not initialised.
 *
 * Complexity O(len). Never blocks. Safe in an interrupt handler. Concurrency: consumer only.
 */
size_t eos_ringbuf_peek(const eos_ringbuf_t *rb, size_t offset, void *out, size_t len);

/**
 * @brief Discard up to @p len of the oldest bytes without copying them.
 * @return number of bytes discarded (0 when @p rb is NULL or not initialised).
 *
 * `eos_ringbuf_skip(rb, SIZE_MAX)` empties the buffer from the consumer side.
 *
 * Complexity O(1). Never blocks. Safe in an interrupt handler. Concurrency: consumer only.
 */
size_t eos_ringbuf_skip(eos_ringbuf_t *rb, size_t len);

/* ---- zero-copy access --------------------------------------------------------------------- */

/**
 * @brief Get the largest *contiguous* block of unread bytes, in place.
 *
 * Use it to hand buffered data straight to something that takes a pointer and a length (a
 * `write()` call, a DMA transmit) and then call eos_ringbuf_read_commit() with the number of
 * bytes actually taken. When the unread data wraps around the end of the storage this returns
 * only the first part; after the commit, the next call returns the rest.
 *
 * @param[out] data  receives a pointer into the storage. Set to NULL when @p rb is NULL or not
 *                   initialised. The pointer is valid until the next consumer-side call.
 * @return length of the block in bytes; 0 when the buffer is empty or on an argument error.
 *
 * Complexity O(1). Never blocks. Safe in an interrupt handler. Concurrency: consumer only.
 */
size_t eos_ringbuf_read_region(const eos_ringbuf_t *rb, const uint8_t **data);

/**
 * @brief Consume @p len bytes previously obtained with eos_ringbuf_read_region().
 * @retval EOS_OK         @p len bytes consumed.
 * @retval EOS_ERR_RANGE  @p len is larger than eos_ringbuf_used(); nothing changed.
 * @retval EOS_ERR_ARG    @p rb is NULL or not initialised.
 *
 * Complexity O(1). Never blocks. Safe in an interrupt handler. Concurrency: consumer only.
 */
eos_status_t eos_ringbuf_read_commit(eos_ringbuf_t *rb, size_t len);

/**
 * @brief Get the largest *contiguous* block of free space, in place.
 *
 * Use it to let something fill the buffer directly (a `read()` call, a DMA receive) and then
 * call eos_ringbuf_write_commit() with the number of bytes actually produced. When the free
 * space wraps around the end of the storage this returns only the first part.
 *
 * Overwrite mode does not apply here: the block never covers unread data.
 *
 * @param[out] data  receives a pointer into the storage. Set to NULL when @p rb is NULL or not
 *                   initialised. The pointer is valid until the next producer-side call.
 * @return length of the block in bytes; 0 when the buffer is full or on an argument error.
 *
 * Complexity O(1). Never blocks. Safe in an interrupt handler. Concurrency: producer only.
 */
size_t eos_ringbuf_write_region(eos_ringbuf_t *rb, uint8_t **data);

/**
 * @brief Publish @p len bytes that were written into the block from eos_ringbuf_write_region().
 * @retval EOS_OK         @p len bytes are now readable.
 * @retval EOS_ERR_RANGE  @p len is larger than eos_ringbuf_free(); nothing changed.
 * @retval EOS_ERR_ARG    @p rb is NULL or not initialised.
 *
 * Complexity O(1). Never blocks. Safe in an interrupt handler. Concurrency: producer only.
 */
eos_status_t eos_ringbuf_write_commit(eos_ringbuf_t *rb, size_t len);

/* ---- queries ------------------------------------------------------------------------------ */

/**
 * @brief Number of unread bytes.
 * @return 0..capacity; 0 when @p rb is NULL or not initialised.
 *
 * Complexity O(1). Safe in an interrupt handler. Concurrency: may be called by the producer or
 * by the consumer. While the other side is running the value is a snapshot: the consumer sees a
 * lower bound (more bytes may arrive), the producer an upper bound (bytes may be consumed). A
 * third context that is neither producer nor consumer may see a value outside 0..capacity.
 */
size_t eos_ringbuf_used(const eos_ringbuf_t *rb);

/**
 * @brief Number of bytes that can be written before the buffer is full.
 * @return 0..capacity; 0 when @p rb is NULL or not initialised.
 *
 * Complexity O(1). Safe in an interrupt handler. Concurrency: as eos_ringbuf_used(); the
 * producer sees a lower bound, the consumer an upper bound.
 */
size_t eos_ringbuf_free(const eos_ringbuf_t *rb);

/**
 * @brief Total capacity in bytes, as given to eos_ringbuf_init().
 * @return capacity; 0 when @p rb is NULL or not initialised.
 *
 * Complexity O(1). Safe from any context.
 */
size_t eos_ringbuf_capacity(const eos_ringbuf_t *rb);

/**
 * @brief True when there is nothing to read (also true for a NULL or uninitialised @p rb).
 *
 * Complexity O(1). Safe in an interrupt handler. Concurrency: as eos_ringbuf_used().
 */
bool eos_ringbuf_is_empty(const eos_ringbuf_t *rb);

/**
 * @brief True when nothing can be written (also true for a NULL or uninitialised @p rb).
 *
 * Complexity O(1). Safe in an interrupt handler. Concurrency: as eos_ringbuf_used().
 */
bool eos_ringbuf_is_full(const eos_ringbuf_t *rb);

#ifdef __cplusplus
}
#endif

#endif /* EOS_RINGBUF_H */

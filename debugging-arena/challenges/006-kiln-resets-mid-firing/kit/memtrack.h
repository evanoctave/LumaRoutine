/**
 * @file memtrack.h
 * @brief Heap accounting layer: malloc/free wrappers that know how many blocks are alive.
 *
 * Every allocation in this project goes through these functions instead of calling the C
 * library directly. In return the program can ask at any moment how many blocks and bytes
 * are still allocated, list them, make an allocation fail on purpose, and stop in a debugger
 * at one particular allocation. The unit tests use the counters to prove that an operation
 * gives back everything it took.
 *
 * The blocks come from the normal C heap, so AddressSanitizer, LeakSanitizer and Valgrind
 * still see every allocation (with memtrack one frame up the stack), and a block that the
 * program forgot is reported by them as lost: memtrack's own bookkeeping does not keep it
 * "reachable".
 *
 * Not thread-safe: call from one thread only.
 *
 * READ-ONLY part of the challenge kit. Do not edit.
 */
#ifndef MEMTRACK_H
#define MEMTRACK_H

#include <stddef.h>
#include <stdio.h>

/** Allocate @p size bytes. Returns NULL on failure (real or injected). */
void *mt_malloc(size_t size);

/** Allocate a zeroed array of @p count elements of @p size bytes. NULL on failure/overflow. */
void *mt_calloc(size_t count, size_t size);

/**
 * Resize a block, with the semantics of the standard realloc():
 *  - on success the returned pointer replaces @p ptr (which must not be used again);
 *  - on FAILURE it returns NULL and @p ptr is still a valid, live block owned by the caller;
 *  - mt_realloc(NULL, n) behaves like mt_malloc(n).
 * A @p size of 0 is rejected (returns NULL, @p ptr untouched) to stay clear of the
 * implementation-defined corner of realloc().
 */
void *mt_realloc(void *ptr, size_t size);

/** Release a block obtained from this module. mt_free(NULL) does nothing. A pointer that is
 *  not a live memtrack block (double free, foreign pointer) aborts with a message. */
void mt_free(void *ptr);

/** Duplicate a NUL-terminated string into a new block. NULL on failure. */
char *mt_strdup(const char *text);

/** Duplicate the first @p len bytes of @p text and append a NUL. NULL on failure. */
char *mt_strndup(const char *text, size_t len);

/** Number of blocks currently allocated and not yet freed. */
size_t mt_live_blocks(void);

/** Sum of the requested sizes of the live blocks. */
size_t mt_live_bytes(void);

/** Highest value mt_live_bytes() has reached since start (or since mt_reset_peak()). */
size_t mt_peak_bytes(void);

/** Restart peak tracking from the current live size. */
void mt_reset_peak(void);

/** Number of successful allocations since start. This is also the serial number of the most
 *  recently allocated block: the first block gets serial 1. */
unsigned long mt_total_allocs(void);

/**
 * Fault injection. After this call the next @p successes allocation requests behave normally
 * and the one after them fails (returns NULL) exactly once; then injection switches itself
 * off. mt_fail_after(0) makes the very next request fail. A negative value cancels.
 */
void mt_fail_after(long successes);

/** True if an injected failure is armed and has not fired yet. */
int mt_fail_pending(void);

/** Heap quota: requests that would push mt_live_bytes() above @p bytes fail. 0 = no quota. */
void mt_set_quota(size_t bytes);

/** Print one line per live block, oldest first: serial number, size, first bytes. */
void mt_dump_live(FILE *out);

/**
 * Debugger hook. When the block with this serial number is about to be returned to its
 * caller, mt_breakpoint() is called. Put a breakpoint on mt_breakpoint, run, and `up`/`bt`
 * to see who allocates that block. The same can be requested without recompiling through
 * the environment variable MT_BREAK_SERIAL. 0 disables.
 */
void mt_break_on_serial(unsigned long serial);

/** Empty function that exists only to carry a debugger breakpoint. */
void mt_breakpoint(void);

#endif /* MEMTRACK_H */

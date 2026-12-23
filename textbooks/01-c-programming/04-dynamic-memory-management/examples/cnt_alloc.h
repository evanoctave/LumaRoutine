/**
 * @file cnt_alloc.h
 * @brief Counting allocator: thin wrappers over malloc/calloc/realloc/free that count live
 *        allocations and can be told to fail on purpose.
 *
 * This is the portable way to make "no leaks" and "every failure path cleans up" into
 * ordinary unit-test assertions. It needs no sanitizer and no Valgrind, so it works on
 * every host, including Apple Silicon macOS. Code under test allocates through these
 * functions (a "seam"); a release build could map them straight to the C library.
 * Not thread-safe.
 *
 * Licence: MIT (see repository LICENSE).
 */
#ifndef CNT_ALLOC_H
#define CNT_ALLOC_H

#include <stddef.h>

void *cnt_malloc(size_t size);
void *cnt_calloc(size_t count, size_t size);
void *cnt_realloc(void *ptr, size_t size);
void cnt_free(void *ptr);

/** Allocations made and not yet freed. A test that ends with a non-zero value has a leak. */
long cnt_live(void);

/** Allocation attempts so far, successful or not. */
long cnt_attempts(void);

/**
 * Fault injection: let the next @p n allocation attempts succeed, then fail every later one
 * by returning NULL (exactly what a real out-of-memory looks like to the caller).
 * A negative @p n turns injection off.
 */
void cnt_fail_after(long n);

/** Zero the counters and turn fault injection off. Call at the start of every test. */
void cnt_reset(void);

#endif /* CNT_ALLOC_H */

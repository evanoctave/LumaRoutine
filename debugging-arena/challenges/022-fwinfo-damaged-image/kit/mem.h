/**
 * @file mem.h
 * @brief The project's debug heap: every allocation in this code base goes through it.
 *
 * Why not plain malloc()/free()?  A general-purpose allocator recycles a freed block within
 * microseconds and never notices a stale pointer, so lifetime bugs show up late, somewhere
 * else, or not at all.  This heap trades speed and memory for determinism:
 *
 *   - every block lives on its own page(s) obtained with mmap();
 *   - mem_free() makes those pages inaccessible and NEVER hands the address out again, so any
 *     later read or write through a stale pointer faults on the spot.  The fault is reported
 *     on stderr (block number, block size, offset) and the process then dies from the signal;
 *   - freeing a block twice, or freeing a pointer that did not come from this heap, is
 *     reported and the process is aborted;
 *   - the first byte after a block's (16-byte rounded) end is a guard page.
 *
 * Block numbers ("serials") count allocations from 1 and are the same on every run of the
 * same program, which makes them usable as breakpoint conditions (see mem_watch_serial).
 *
 * Build with -DMEM_PASSTHROUGH to turn the functions into thin wrappers around the C library
 * (still counted); the Makefile does that for `make SAN=1`, where AddressSanitizer does the
 * checking instead.
 *
 * Not thread-safe.  POSIX only (mmap, mprotect, sigaction).
 */
#ifndef KIT_MEM_H
#define KIT_MEM_H

#include <stddef.h>

/** Allocate @p size bytes (a size of 0 is treated as 1). Contents are indeterminate. NULL on failure. */
void *mem_alloc(size_t size);

/** Allocate @p count * @p size zeroed bytes. NULL on failure or overflow. */
void *mem_calloc(size_t count, size_t size);

/** Duplicate a NUL-terminated string into a new block. NULL on failure. */
char *mem_strdup(const char *s);

/** Release a block. NULL is ignored. Anything else must be a live block from this heap. */
void mem_free(void *ptr);

/** Number of blocks currently allocated and not yet freed. */
size_t mem_live(void);

/** Number of blocks allocated since the program started. */
size_t mem_total(void);

/**
 * Debugger aid.  Set this to a block number (for example from gdb: `set var mem_watch_serial = 7`)
 * and put a breakpoint on mem_watch_hit(): the heap calls it when that block is allocated and
 * again when it is freed.  0 disables the feature.
 */
extern unsigned mem_watch_serial;

/** Does nothing; exists only as a place to put a breakpoint. See mem_watch_serial. */
void mem_watch_hit(unsigned serial, void *ptr);

#endif /* KIT_MEM_H */

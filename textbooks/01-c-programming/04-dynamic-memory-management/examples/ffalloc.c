/**
 * @file ffalloc.c
 * @brief First-fit allocator with splitting and immediate coalescing (teaching code).
 *
 * Strict-aliasing note: an allocator hands out bytes of one array as objects of other types.
 * ISO C has no fully conforming way to write that over a declared array; every real allocator
 * (newlib, glibc, FreeRTOS heap_4) relies on the same technique. The headers are only ever
 * accessed as `struct ff_block`, and payload bytes belong to the caller.
 */
#include "ffalloc.h"

#include <stdalign.h>
#include <stdint.h>

/** Strictest fundamental alignment: 16 on x86-64 Linux, 8 on 32-bit Arm. */
#define FF_ALIGN ((size_t)alignof(max_align_t))

/** Bit 0 of `size` marks an allocated block. Sizes are multiples of FF_ALIGN (>= 8), so the
 *  low bits of a real size are always zero and are free to carry flags. */
#define FF_USED ((size_t)1)

struct ff_block {
    size_t size;           /* whole block in bytes, header included; bit 0 = FF_USED */
    struct ff_block *next; /* next free block by address; meaningful only while free */
};

/** Header size rounded up so that header + payload keeps the payload aligned. */
#define FF_HDR ((sizeof(struct ff_block) + FF_ALIGN - 1u) / FF_ALIGN * FF_ALIGN)

/** Smallest block worth creating: a header plus one alignment unit of payload. */
#define FF_MIN_BLOCK (FF_HDR + FF_ALIGN)

static size_t block_size(const struct ff_block *b)
{
    return b->size & ~FF_USED;
}

static bool block_used(const struct ff_block *b)
{
    return (b->size & FF_USED) != 0u;
}

static const unsigned char *block_end(const struct ff_block *b)
{
    return (const unsigned char *)b + block_size(b);
}

size_t ff_header_size(void)
{
    return FF_HDR;
}

bool ff_init(ff_heap_t *heap, void *buffer, size_t size)
{
    if (heap == NULL || buffer == NULL) {
        return false;
    }
    /* The caller's buffer may start at any address: skip bytes until FF_ALIGN is met. */
    uintptr_t addr = (uintptr_t)buffer;
    size_t skip = (size_t)((FF_ALIGN - (addr % FF_ALIGN)) % FF_ALIGN);
    if (size < skip) {
        return false;
    }
    size_t usable = (size - skip) / FF_ALIGN * FF_ALIGN; /* trim the tail too */
    if (usable < FF_MIN_BLOCK) {
        return false;
    }
    heap->start = (unsigned char *)buffer + skip;
    heap->end = heap->start + usable;

    /* The whole region starts life as one free block. */
    struct ff_block *first = (struct ff_block *)(void *)heap->start;
    first->size = usable;
    first->next = NULL;
    heap->free_list = first;
    return true;
}

void *ff_alloc(ff_heap_t *heap, size_t size)
{
    if (heap == NULL || size == 0u) {
        return NULL;
    }
    /* Reject sizes whose rounding or header would overflow size_t. */
    if (size > SIZE_MAX - FF_HDR - (FF_ALIGN - 1u)) {
        return NULL;
    }
    size_t need = FF_HDR + (size + FF_ALIGN - 1u) / FF_ALIGN * FF_ALIGN;

    /* `link` always points at the pointer that refers to `b` (the list head or the previous
     * block's `next`), so unlinking needs no special case for the first element. */
    struct ff_block **link = &heap->free_list;
    for (struct ff_block *b = *link; b != NULL; link = &b->next, b = b->next) {
        if (b->size < need) {
            continue; /* first fit: take the first block that is big enough */
        }
        if (b->size - need >= FF_MIN_BLOCK) {
            /* Split: the front becomes the allocation, the tail stays on the free list
             * in the same list position (address order is preserved). */
            struct ff_block *rest = (struct ff_block *)(void *)((unsigned char *)b + need);
            rest->size = b->size - need;
            rest->next = b->next;
            *link = rest;
            b->size = need;
        } else {
            /* Remainder too small to hold a block: hand out the whole thing. The extra
             * bytes are internal fragmentation. */
            *link = b->next;
        }
        b->size |= FF_USED;
        b->next = NULL;
        return (unsigned char *)b + FF_HDR;
    }
    return NULL; /* no single free block is large enough */
}

bool ff_free(ff_heap_t *heap, void *ptr)
{
    if (heap == NULL) {
        return false;
    }
    if (ptr == NULL) {
        return true; /* same contract as free(NULL) */
    }
    /* Compare as integers: relational operators on pointers into different objects are
     * undefined, and the whole point of this test is that `ptr` may be such a pointer. */
    uintptr_t addr = (uintptr_t)ptr;
    if (addr < (uintptr_t)heap->start + FF_HDR || addr >= (uintptr_t)heap->end) {
        return false; /* not from this heap */
    }
    unsigned char *p = ptr;
    if ((size_t)(p - heap->start) % FF_ALIGN != 0u) {
        return false; /* no payload starts at an unaligned offset */
    }
    struct ff_block *b = (struct ff_block *)(void *)(p - FF_HDR);
    size_t size = block_size(b);
    if (!block_used(b) || size < FF_MIN_BLOCK || size % FF_ALIGN != 0u ||
        size > (size_t)(heap->end - (unsigned char *)b)) {
        return false; /* double free, or the header is not a header */
    }
    b->size = size; /* clears FF_USED */

    /* Find the free neighbours by address: prev < b < next. */
    struct ff_block *prev = NULL;
    struct ff_block *next = heap->free_list;
    while (next != NULL && next < b) {
        prev = next;
        next = next->next;
    }
    b->next = next;
    if (prev != NULL) {
        prev->next = b;
    } else {
        heap->free_list = b;
    }
    /* Coalesce forward, then backward. Doing it on every free keeps the invariant
     * "no two adjacent free blocks", which is what bounds external fragmentation. */
    if (next != NULL && block_end(b) == (const unsigned char *)next) {
        b->size += next->size;
        b->next = next->next;
    }
    if (prev != NULL && block_end(prev) == (const unsigned char *)b) {
        prev->size += b->size;
        prev->next = b->next;
    }
    return true;
}

void ff_walk(const ff_heap_t *heap, ff_visit_fn visit, void *ctx)
{
    if (heap == NULL || visit == NULL) {
        return;
    }
    const unsigned char *p = heap->start;
    while (p < heap->end) {
        const struct ff_block *b = (const struct ff_block *)(const void *)p;
        size_t size = block_size(b);
        if (size < FF_MIN_BLOCK || size > (size_t)(heap->end - p)) {
            return; /* corrupted header: stop rather than walk off the buffer */
        }
        visit((size_t)(p - heap->start), size, block_used(b), ctx);
        p += size;
    }
}

void ff_get_stats(const ff_heap_t *heap, ff_stats_t *out)
{
    if (heap == NULL || out == NULL) {
        return;
    }
    ff_stats_t s = {0};
    s.heap_bytes = (size_t)(heap->end - heap->start);
    const unsigned char *p = heap->start;
    while (p < heap->end) {
        const struct ff_block *b = (const struct ff_block *)(const void *)p;
        size_t size = block_size(b);
        if (size < FF_MIN_BLOCK || size > (size_t)(heap->end - p)) {
            break;
        }
        if (block_used(b)) {
            s.used_bytes += size;
            s.used_blocks++;
        } else {
            s.free_bytes += size;
            s.free_blocks++;
            if (size - FF_HDR > s.largest_free) {
                s.largest_free = size - FF_HDR;
            }
        }
        p += size;
    }
    *out = s;
}

bool ff_check(const ff_heap_t *heap)
{
    if (heap == NULL || heap->start == NULL || heap->end <= heap->start) {
        return false;
    }
    const struct ff_block *expect_free = heap->free_list; /* next free-list entry due */
    bool prev_was_free = false;
    const unsigned char *p = heap->start;
    while (p < heap->end) {
        const struct ff_block *b = (const struct ff_block *)(const void *)p;
        size_t size = block_size(b);
        if (size < FF_MIN_BLOCK || size % FF_ALIGN != 0u || size > (size_t)(heap->end - p)) {
            return false; /* bad size: header overwritten or not a block boundary */
        }
        if (block_used(b)) {
            prev_was_free = false;
        } else {
            if (prev_was_free) {
                return false; /* two adjacent free blocks: a coalesce was missed */
            }
            if (b != expect_free) {
                return false; /* free list out of order or missing this block */
            }
            expect_free = b->next;
            prev_was_free = true;
        }
        p += size;
    }
    /* Blocks must tile the region exactly, and the list must not name anything else. */
    return p == heap->end && expect_free == NULL;
}

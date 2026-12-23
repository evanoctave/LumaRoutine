---
id: tb-1-04-dynamic-memory-management
title: Dynamic memory management
type: chapter
domain: c
tags: [malloc, free, realloc, heap, allocator, fragmentation, ownership, asan, valgrind, arena, memory-pool, sbrk, firmware]
difficulty: 3
status: draft
prerequisites: [tb-1-02-pointers-arrays-strings, tb-1-03-memory-model-stack-heap-static]
next: [tb-1-05-structs-unions-layout-endianness, tb-1-10-data-structures-in-c]
verified: "examples, exercise solutions and lab built with gcc 13.3 and clang 18.1 (-std=c11 -Wall -Wextra -Wpedantic -Werror) on Linux x86-64 and run; unit tests also run under gcc -fsanitize=address,undefined; AddressSanitizer, LeakSanitizer and Valgrind 3.22 reports pasted from real gcc runs; clang sanitizer builds and MemorySanitizer NOT run (runtime libraries not installed); mcu/ demo built with arm-none-eabi-gcc 13.2 and run on QEMU 8.2 lm3s6965evb; not built on macOS; not hardware-tested"
updated: 2026-12-22
---

# 1.04 — Dynamic memory management

> **Why this matters**
> Most of the memory bugs that crash servers, brick devices and become security advisories are
> heap bugs: a block freed twice, used after it was freed, or written one byte too far. To
> avoid them you need to know what `malloc` promises, what the allocator behind it actually does
> with your bytes, and who is responsible for giving them back. In firmware the question is
> sharper still: a general-purpose heap can fail after months of uptime for reasons no test on
> your desk will show, which is why most embedded teams restrict it and why you must be able to
> build the alternatives yourself.

## Learning objectives

After this chapter you can:

- state the exact contract of `malloc`, `calloc`, `realloc`, `free` and `aligned_alloc`,
  including zero-size requests, failure, and what is indeterminate afterwards;
- write a `realloc` call that cannot leak, and an allocation size that cannot overflow;
- explain how an allocator works inside: headers, free lists, splitting, coalescing;
- distinguish internal from external fragmentation and compute both for a given heap state;
- explain where heap memory comes from on Linux (`brk`, `mmap`) and why `free` rarely lowers a
  process's memory use;
- design an API whose ownership rules are unambiguous, and implement its failure paths with
  the goto-cleanup pattern;
- recognise the six heap bug classes, read an AddressSanitizer or Valgrind report for each,
  and test for leaks on any platform by counting allocations;
- choose between a general heap, an arena, a fixed-block pool and static allocation, and
  justify the choice by determinism and fragmentation;
- explain where the heap of a microcontroller lives, what `_sbrk` does, and how a heap–stack
  collision happens.

## Prerequisites and where this leads

You need pointers and pointer arithmetic
([1.02 Pointers, arrays and strings](../02-pointers-arrays-strings/README.md)) and the three
storage durations with the layout of a process's address space
([1.03 The memory model](../03-memory-model-stack-heap-static/README.md)). The C++
`new`/`delete` you know from CPSC 131 sit on top of the allocator described here; C has no
destructors or smart pointers, so what those do for you is done by hand in this chapter.

This chapter leads to:

- [1.05 Structs, unions, layout and endianness](../05-structs-unions-layout-endianness/README.md)
  — alignment and padding;
- [1.07 Undefined behavior and the integer rules](../07-undefined-behavior-and-integer-rules/README.md)
  — what "undefined" licenses the compiler to do;
- [1.10 Data structures in C](../10-data-structures-in-c/README.md) — lists, trees and hash
  tables built from these allocation patterns;
- [2.02 RAII and resource management](../../02-modern-cpp/02-raii-and-resource-management/README.md)
  — the C++ answer to the ownership problem;
- [3.09 Debugging tools and methodology](../../03-machine-level/09-debugging-tools-and-methodology/README.md)
  — the sanitizers and Valgrind in depth;
- [4.02 Bare-metal programming and startup](../../04-embedded-systems/02-bare-metal-programming-and-startup/README.md)
  and [4.17 RTOS fundamentals and FreeRTOS](../../04-embedded-systems/17-rtos-fundamentals-and-freertos/README.md)
  — linker scripts, `_sbrk`, and the FreeRTOS heap implementations;
- [6.04 Virtual memory](../../06-linux-networking-systems/04-virtual-memory/README.md) — what
  `brk` and `mmap` do underneath.

## 1. The problem the heap solves, and what it costs

Chapter 1.03 gave you two kinds of storage whose lifetime the compiler manages: automatic
variables, which live as long as their block, and static objects, which live for the whole
run and have a size fixed at build time. Neither fits an object whose size is only known at
run time, or which must outlive the function that creates it without living forever: a line
read from a file, a node added to a list, a packet waiting in a queue.

The **heap** (the C standard calls it *allocated storage*) is the answer: a region of memory
managed by a library, the **allocator**, from which a program requests a block of any size at
any time and returns it at any later time, in any order. That freedom has three costs, and
the rest of the chapter is about them.

1. **Time.** Stack allocation is one subtraction from the stack pointer. A heap allocation is
   a search through a data structure whose shape depends on the entire history of the
   program. It is usually fast; it is not bounded.
2. **Space.** Every block carries bookkeeping, sizes are rounded up, and the free memory ends
   up scattered in pieces that may each be too small to use. This is *fragmentation*.
3. **Correctness.** The compiler no longer ends lifetimes for you. Every block must be
   released exactly once, by somebody, after its last use. C checks none of this.

## 2. The four functions: exact contracts

All four are declared in `<stdlib.h>`. The wording below follows the C11 standard,
section 7.22.3; where C17 or C23 changed something, it is noted.

### 2.1 `malloc`

`void *malloc(size_t size)` returns a pointer to a block of at least `size` bytes, or `NULL`
if it cannot. Three properties matter:

- **The contents are indeterminate.** Not zero: whatever bytes the previous user of that
  memory left there. Reading them before writing is a bug (section 5).
- **The pointer is aligned for any object type with fundamental alignment** (section 2.6), so
  you may store an `int`, a `double`, a struct or an array of them in it.
- **You get no way to ask how big the block is.** The size is your responsibility to remember.

The idiom that makes the size hard to get wrong derives it from the pointer being assigned:

```c
struct sample *s = malloc(n * sizeof *s);   /* n elements of whatever s points to */
if (s == NULL) { /* handle the failure */ }
```

`sizeof *s` stays correct if the type of `s` changes, and `sizeof` does not evaluate its
operand, so the dereference is harmless. Do not cast the result in C: `void *` converts
implicitly, and a cast is one more place to get the type wrong. (C++ requires the cast.)

The product `n * sizeof *s` is computed in `size_t` and **wraps on overflow**. If a corrupt
file or an attacker controls `n`, the product can wrap to a small number: `malloc` succeeds
with a tiny block and the loop that fills "n elements" writes far past it. Check
`n > SIZE_MAX / sizeof *s` first, or use `calloc`.

### 2.2 `calloc`

`void *calloc(size_t count, size_t size)` allocates room for `count` objects of `size` bytes
each and sets **all bits to zero**. Because it receives the two factors separately, the
library does the overflow check: a conforming `calloc` fails rather than return a block that
is too small. Zeroing can also be free, because memory just obtained from the operating
system is already zero-filled and `calloc` knows that.

All-bits-zero is `0` for every integer type. The standard does not promise that it is a null
pointer or the floating-point value `0.0`, although on every platform in this repository it
is both.

### 2.3 `realloc`

`void *realloc(void *ptr, size_t size)` changes the size of a block. Think of it as: allocate
a new block, copy the first `min(old, new)` bytes, free the old block, return the new one.
The allocator may do it in place as an optimisation.

| Call | Result |
|---|---|
| `realloc(NULL, n)` | exactly `malloc(n)` |
| success | returns the new block; the first `min(old, new)` bytes are preserved; any added bytes are indeterminate; **the old pointer is invalid**, even if the returned address is numerically the same |
| failure | returns `NULL`; **the old block is untouched and still allocated** |
| `realloc(p, 0)` | implementation-defined in C11, declared obsolescent in C17, undefined behaviour in C23: never write it; call `free(p)` |

The failure row produces the most common `realloc` bug:

```c
buf = realloc(buf, new_size);       /* WRONG: on failure buf becomes NULL ... */
                                    /* ... and the only pointer to the old block is gone */
```

Always receive the result in a temporary, and replace the original only on success:

```c
/* examples/01_alloc_basics.c (excerpt from int_vec_push; comments abridged) */
int *grown = realloc(v->data, new_cap * sizeof *v->data);
if (grown == NULL) {
    return -1;               /* v->data is still valid and still owned by v */
}
v->data = grown;             /* the old pointer value is now invalid, even if it is equal */
v->capacity = new_cap;
```

The success row has its own trap: **every other pointer into the old block is now dangling.**
If you kept `int *first = &v->data[0]` and then pushed an element that triggered a `realloc`,
`first` points into freed memory. Section 5 shows this bug being caught.

How much to grow by matters. Growing a 1,000-element array four elements at a time needs 250
calls and, if every call moves the block, copies $4 + 8 + \dots + 996 = 124{,}500$ elements.
Doubling the capacity (4, 8, …, 1024) needs 8 resizes and copies at most
$4 + 8 + \dots + 512 = 1020$. In general, doubling to reach $n$ elements copies fewer than

$$\sum_{k=0}^{\lceil \log_2 n \rceil - 1} 2^k \;<\; 2n$$

elements in total, so the *average* (amortised) cost per append is constant. For real-time
code the same figure is a warning: one unlucky append costs $O(n)$.

### 2.4 `free`

`void free(void *ptr)` returns a block to the allocator. The complete rules:

- `free(NULL)` does nothing. You never need `if (p) free(p);`.
- Otherwise `ptr` must be **exactly** a value returned by `malloc`, `calloc`, `realloc` or
  `aligned_alloc` and not yet freed. A pointer into the middle of a block, a pointer to a
  local or static object, or a pointer already freed are all undefined behaviour.
- After `free(p)` the *value* of `p` is indeterminate. Dereferencing it is undefined, and so,
  strictly, is comparing it.

`free` takes no size and returns no status: the allocator finds the size in its own
bookkeeping (section 3) and has no way to report misuse.

### 2.5 Failure and zero-size requests

**Failure.** Allocation functions report failure by returning `NULL` (POSIX also sets `errno`
to `ENOMEM`). What that looks like in practice depends on the platform:

- On a **microcontroller** failure is ordinary: the heap is a few kilobytes, and `NULL` comes
  back as soon as it is full or fragmented (section 7).
- On **Linux** the default policy is *overcommit*: `malloc` hands out address space, and
  physical memory is attached only when a page is first written. A large request can succeed
  and the process be killed later by the kernel's out-of-memory killer (NOTES section of
  `malloc(3)`). `NULL` still occurs (address-space exhaustion, resource limits, 32-bit
  targets), but a non-NULL result does not prove the memory exists.

Every call must be checked, and then there are few honest options: propagate an error to the
caller (libraries must), release a cache and retry, or stop in a controlled way.
Dereferencing `NULL` is not one of them: on a Cortex-M, address 0 is usually readable flash,
so the "crash" may never come.

**Zero size.** `malloc(0)` is implementation-defined: it returns either `NULL` or a unique
pointer that must not be dereferenced and must still be freed. Correct code works with both;
simpler code never asks for zero bytes.

### 2.6 Alignment

Processors require (or strongly prefer) that an object sit at an address that is a multiple
of its type's *alignment*: 4 for a 32-bit `int`, 8 for a `double`. `malloc` cannot know what
you will store, so it aligns every block for the worst case, the alignment of `max_align_t`
from `<stddef.h>`: 16 on x86-64 Linux, 8 on 32-bit Arm.

Some objects need more: a 64-byte cache line, a vector register, a DMA buffer. For those C11
adds

```c
void *line = aligned_alloc(64, 128);    /* alignment, then size */
```

The alignment must be one the implementation supports (in practice a power of two). C11
requires `size` to be a multiple of `alignment`; C17 relaxed the wording, but pass a multiple
anyway. The result is released with ordinary `free`. POSIX has the older `posix_memalign`;
exercise 8 has you build the mechanism on top of plain `malloc`, a classic interview
question.

`examples/01_alloc_basics.c` runs every contract in this section; lines marked `[impl]` print
implementation-defined values:

```text
$ make run-basics
malloc : a[4] = 16
calloc : z[0..4] = 0 0 0 0 0
wrap   : (SIZE_MAX/4 + 2) * 4 as size_t = 4
wrap   : guard `count > SIZE_MAX / 4` is true (reject the request)
malloc : malloc(0) -> non-NULL  [impl]
realloc: len = 1000, capacity = 1024, v[999] = 999
realloc: block moved 0 time(s) in 8 resizes  [impl]
align  : alignof(max_align_t) = 16  [impl]
align  : malloc result % alignof(max_align_t) = 0
align  : aligned_alloc(64, 128) % 64 = 0
```

Look again at "moved 0 time(s)". On this run glibc extended the block in place every time,
because nothing had been allocated after it. The same program built with `make SAN=1` prints
`moved 8 time(s)`: AddressSanitizer's allocator never resizes in place. A stale pointer into
the vector would have "worked" in the first build and failed in the second.

## 3. Inside an allocator

`malloc` is ordinary library code. What it does explains the costs in section 1 and most of
the symptoms in section 5.

### 3.1 Where the memory comes from

The allocator does not own memory; it obtains large regions from the operating system and
subdivides them. On Linux there are two sources:

- **The program break.** The kernel keeps, per process, the end address of the data segment.
  The `brk`/`sbrk` system calls move it up (more heap) or down. This gives one contiguous
  region that can only grow and shrink at its top end.
- **Anonymous `mmap`.** Asks the kernel for a fresh, zero-filled, page-aligned region anywhere
  in the address space, which can be returned independently with `munmap`.

glibc serves small requests from the break region and gives each large request (by default
128 KiB or more: `M_MMAP_THRESHOLD` in `mallopt(3)`, adjusted upward at run time) its own
mapping. On this chapter's test machine a 100 KiB `malloc` returned an address just below the
break and a 200 KiB one an address in the `mmap` area, as predicted.

```mermaid
flowchart TD
    A["malloc(n)"] --> B{"n >= mmap threshold?<br/>(glibc default 128 KiB)"}
    B -- yes --> C["mmap a private region<br/>for this block alone"]
    B -- no --> D{"a free block of<br/>suitable size exists?"}
    D -- yes --> E["unlink it from its free list<br/>split off any large remainder"]
    D -- no --> F["grow the heap: move the<br/>program break up (brk/sbrk)"]
    F --> G{"kernel agreed?"}
    G -- yes --> E
    G -- no --> H["return NULL"]
    C --> I["return pointer just<br/>past the block header"]
    E --> I
```

`sbrk` is deprecated on macOS, whose allocator obtains its regions by mapping; the principle
is the same. On a microcontroller there is no operating system to ask: section 7 shows what
plays the role of `sbrk` there.

### 3.2 The block header

`free(p)` receives only a pointer, yet must know how large the block is. The allocator stores
that in a small **header** immediately in front of the address it gave you:

```text
            pointer returned by malloc
                      v
  +-------------------+------------------------------+-------------------+----------
  | header            | payload (your bytes)         | header            | payload
  | size | flags      | ... rounded up to alignment  | size | flags      | ...
  +-------------------+------------------------------+-------------------+----------
  ^ block start                                      ^ next block = block start + size
```

Three consequences follow directly from this picture:

- **Overhead per block.** On 64-bit glibc the header is 8 bytes and the smallest block is 32
  bytes: measured on the test machine, `malloc(1)` through `malloc(24)` all yield 24 usable
  bytes, `malloc(25)` yields 40. A million 16-byte list nodes therefore occupy 32 MB, not 16.
- **Why overflows are so destructive.** Writing one byte past your payload writes into the
  *next block's header*. Nothing fails at that moment; the allocator trips over the corrupted
  size much later, inside an unrelated `malloc` or `free`.
- **Why `free` needs the exact pointer.** It subtracts the header size from the address you
  pass and trusts whatever it finds there.

Because block sizes are multiples of the alignment (8 or 16), the low bits of the size field
are always zero, and allocators reuse them as flags. The teaching allocator in
[`examples/ffalloc.c`](examples/ffalloc.c) does exactly this:

```c
/* examples/ffalloc.c (excerpt; comments abridged) */
#define FF_USED ((size_t)1)   /* bit 0 of `size` marks an allocated block */

struct ff_block {
    size_t size;              /* whole block in bytes, header included; bit 0 = FF_USED */
    struct ff_block *next;    /* next free block by address; meaningful only while free */
};
```

### 3.3 The free list and placement policy

The allocator must find a free block quickly. The simplest structure is a **free list**: a
linked list of the free blocks, with the links stored inside the free blocks themselves (they
are free, so nobody else is using those bytes). Allocation walks the list for a block that is
big enough. Which one it takes is the *placement policy*:

- **First fit** takes the first block that is large enough. Fast, and with an address-ordered
  list it tends to keep large blocks intact at the high end.
- **Best fit** takes the smallest block that is large enough. It wastes least per allocation
  but examines the whole list and leaves many tiny slivers.
- **Segregated fits** keep a separate list per size class ("bin"), so the search starts where
  every block fits. Production allocators (glibc, jemalloc, TLSF) are variations of this.

### 3.4 Splitting and coalescing

If the chosen block is larger than needed, the allocator **splits** it: the front becomes the
allocation and the remainder stays free. If the remainder would be too small to hold a header
plus a minimal payload, splitting is skipped and the caller silently gets the extra bytes.

```c
/* examples/ffalloc.c (excerpt from ff_alloc; comments abridged) */
if (b->size - need >= FF_MIN_BLOCK) {
    struct ff_block *rest = (struct ff_block *)(void *)((unsigned char *)b + need);
    rest->size = b->size - need;
    rest->next = b->next;
    *link = rest;             /* the remainder takes b's place in the free list */
    b->size = need;
} else {
    *link = b->next;          /* too small to split: hand out the whole block */
}
```

Splitting alone would grind the heap into ever smaller pieces. The inverse operation,
**coalescing**, merges a freed block with any free block that is physically adjacent to it.
With an address-ordered free list the neighbours are easy to find: walk the list to the
position where the freed block belongs, then compare addresses.

```c
/* examples/ffalloc.c (excerpt from ff_free; comments abridged): prev < b < next by address */
if (next != NULL && block_end(b) == (const unsigned char *)next) {
    b->size += next->size;            /* merge with the block after */
    b->next = next->next;
}
if (prev != NULL && block_end(prev) == (const unsigned char *)b) {
    prev->size += b->size;            /* merge with the block before */
    prev->next = b->next;
}
```

Doing this on every `free` maintains the invariant *no two free blocks are adjacent*, which
the tests check after every operation. The cost is that `ff_free` walks the free list,
$O(\text{free blocks})$; production allocators avoid the walk with *boundary tags*, a copy of
the size at the end of each block.

### 3.5 Fragmentation

**Internal fragmentation** is memory inside allocated blocks that the program did not ask
for: headers, rounding, and unsplit remainders. In the teaching allocator on a 64-bit host a
1-byte request consumes a 32-byte block: 16 bytes of header and 15 of padding.

**External fragmentation** is free memory that exists but is unusable because it is in pieces
each smaller than the request. It is the dangerous kind, because it depends on history. A
useful single number is

$$F = 1 - \frac{L}{T}$$

where $T$ is the total free memory and $L$ the largest free block. $F = 0$ means all free
memory is one block; $F \to 1$ means it is scattered. The worked example below reaches a
state with $T = 192$ bytes free in blocks of 128 and 64, so $F = 1 - 128/192 = 0.33$, and a
request that needs a 176-byte block fails with 192 bytes free.

A C allocator **cannot fix this by moving blocks**: your program holds raw pointers to them
and the allocator has no way to find and update those pointers. For any allocator that does
not move blocks there are request sequences that waste a large fraction of the heap, so the
only complete defence is to restrict what the program may request (section 6).

### 3.6 Why `free` rarely gives memory back to the OS

`free` returns a block to the *allocator*, not to the operating system. The break region can
only shrink from its top, so glibc lowers the break only when the topmost block is free and
larger than `M_TRIM_THRESHOLD` (128 KiB by default). One small live block near the top pins
everything below it: a server that allocates a gigabyte of small objects and frees nearly all
of them typically still shows a gigabyte of resident memory, and that is not a leak. Blocks
that were individually `mmap`-ed are the exception: freeing one unmaps it at once. Judge
leaks by whether memory use grows without bound under a steady workload, not by whether it
falls after a peak.

## 4. Ownership

The bugs you will actually write are *ownership* bugs: two parts of a program disagree about
who must free a block. C has no language support for ownership, so it is handled by
convention, and the convention must be written down.

**The rule.** At every moment each live block has exactly one **owner**: the piece of code
responsible for eventually freeing it. Other code may *borrow* the pointer, using it for a
bounded time without freeing or keeping it. Ownership can be *transferred*, at which point
the previous owner must stop using the pointer.

A pointer moves through these states; every heap bug in section 5 is one of the transitions
marked as a bug.

```mermaid
stateDiagram-v2
    [*] --> Owned: malloc / calloc / realloc succeeds
    Owned --> Owned: read, write within bounds, lend to a callee
    Owned --> Owned: transfer to a new owner
    Owned --> Freed: owner calls free (exactly once)
    Owned --> Leaked: last pointer lost or program forgets (BUG leak)
    Owned --> Corrupt: write outside the block (BUG overflow)
    Freed --> UseAfterFree: any read or write (BUG)
    Freed --> DoubleFree: free again (BUG)
    Freed --> [*]: pointer discarded or set to NULL
```

Two API conventions cover almost every case.

**Caller-allocates.** The caller supplies the buffer and its size; the function fills it and
never allocates. `snprintf`, `read` and `memcpy` work this way. Nothing changes hands, the
caller chooses the storage (stack, static, pool), and the function cannot leak. The price is
that the caller must know or query the size. This is the default in firmware.

**Callee-allocates.** The function allocates and returns the block; the *caller becomes the
owner*. `strdup` and `fopen` work this way. It must come with a matching release function,
because the caller cannot know how the object was built. `examples/image.h` shows both, with
the ownership stated in the header where a user of the API will read it:

```c
/* examples/image.h (excerpt) */
/**
 * @param name   borrowed for the duration of the call; the image stores its own copy.
 * @param out    receives the new image on success. Ownership transfers to the caller, who
 *               must release it with image_destroy(). On failure *out is set to NULL and
 *               there is nothing to release.
 */
int image_create(const char *name, size_t width, size_t height, struct image **out);

/** Release an image and everything it owns. image_destroy(NULL) does nothing. */
void image_destroy(struct image *img);
```

A pointer parameter or struct member with no such statement is a defect waiting for a second
programmer.

**The goto-cleanup pattern.** A function that acquires several resources has several places
where it can fail, and each must release everything acquired so far. Writing the releases out
at every `return` duplicates code, and the duplicate that is forgotten is the leak. The
idiomatic C solution is a single exit path reached by `goto`:

```c
/* examples/image.c (excerpt from image_create; comments abridged) */
img = cnt_calloc(1, sizeof *img);       /* zeroed: img->name and img->pixels start NULL */
if (img == NULL) {
    goto fail;
}
img->name = cnt_malloc(name_len);
if (img->name == NULL) {
    goto fail;
}
memcpy(img->name, name, name_len);
img->pixels = cnt_calloc(width, height);
if (img->pixels == NULL) {
    goto fail;
}
*out = img;                             /* ownership moves to the caller here, and only here */
return IMAGE_OK;

fail:
    image_destroy(img);                 /* releases whatever was acquired; NULLs are skipped */
    return IMAGE_ERR_NOMEM;
```

It works because every pointer starts as `NULL` (hence `calloc` for the struct) and
`free(NULL)` is a no-op, so the cleanup is correct however far construction got. This is the
one widely accepted use of `goto` in C; the Linux kernel is full of it. The `cnt_` prefix is
a test seam explained in section 5.3.

Setting a pointer to `NULL` after freeing it is cheap hygiene: a later accidental use then
faults at address 0 instead of silently corrupting a reused block. It protects only that one
variable; copies of the pointer elsewhere stay dangling.

## 5. The six bug classes and the tools that find them

| Bug | What happens mechanically | Typical symptom without tools |
|---|---|---|
| **Leak** | a block is never freed and its last pointer is lost | memory use grows; failure hours or weeks later |
| **Double free** | a block is put on the free list twice | the allocator later hands the same block to two callers |
| **Use after free** | a dangling pointer is read or written | data of whoever owns the block now is read or corrupted |
| **Invalid free** | `free` reads a "header" that is not one | free-list corruption or an abort inside `free` |
| **Heap buffer overflow** | a write runs past the block into the next header or payload | a crash in an unrelated `malloc`/`free` later |
| **Uninitialised read** | fresh `malloc` memory is read before being written | behaviour changes between runs, builds and machines |

All six are undefined behaviour or lead to it, so no symptom is required to appear.
`examples/bugs/` has one small program for each. Run without tools on the test machine
(glibc 2.39), two aborted with a glibc message (`free(): double free detected in tcache 2`
and `free(): invalid pointer`) and the other four **ran to completion with exit status 0**:
the overflow printed the right string, the use-after-free printed the value it had just
written through the dangling pointer. Passing tests prove nothing about heap correctness.

### 5.1 AddressSanitizer

AddressSanitizer (ASan) is a compiler feature of gcc and clang: build *and link* with
`-fsanitize=address -g`. The compiler inserts a check before every memory access, and the
runtime replaces `malloc` with one that

- surrounds every block with **redzones**, bytes no valid access may touch;
- keeps **shadow memory**, one byte describing every 8 bytes of the address space, recording
  what is currently addressable;
- puts freed blocks in a **quarantine** instead of reusing them at once, so a dangling pointer
  keeps pointing at memory marked "freed";
- records a stack trace at every allocation and every free.

Programs run roughly twice as slow: cheap enough to leave on for all tests. The reports below
are real output of `make run-bugs`, shortened only by removing C-library start-up frames,
return addresses and the shadow-memory dump.

**Heap buffer overflow** (`bugs/bug_heap_overflow.c`: `malloc(len)` where `len + 1` was
needed):

```text
==22535==ERROR: AddressSanitizer: heap-buffer-overflow on address 0x502000000018 ...
WRITE of size 1 at 0x502000000018 thread T0
    #0 ... in duplicate bugs/bug_heap_overflow.c:19
    #1 ... in main bugs/bug_heap_overflow.c:26
0x502000000018 is located 0 bytes after 8-byte region [0x502000000010,0x502000000018)
allocated by thread T0 here:
    #0 ... in malloc
    #1 ... in duplicate bugs/bug_heap_overflow.c:14
SUMMARY: AddressSanitizer: heap-buffer-overflow bugs/bug_heap_overflow.c:19 in duplicate
```

Read every report the same way: the first line names the bug class; next comes the bad access
(read or write, size, stack); the "is located" line places the address relative to a block;
the last trace says where that block was allocated. Here: a 1-byte write, 0 bytes after an
8-byte block allocated on line 14. That is the missing terminator.

**Use after free** (`bugs/bug_use_after_free.c`: a pointer into a vector kept across a
`realloc`):

```text
==22533==ERROR: AddressSanitizer: heap-use-after-free on address 0x502000000010 ...
WRITE of size 4 at 0x502000000010 thread T0
    #0 ... in main bugs/bug_use_after_free.c:45
0x502000000010 is located 0 bytes inside of 16-byte region [0x502000000010,0x502000000020)
freed by thread T0 here:
    #0 ... in realloc
    #1 ... in vec_push bugs/bug_use_after_free.c:21
    #2 ... in main bugs/bug_use_after_free.c:42
previously allocated by thread T0 here:
    #0 ... in realloc
    #1 ... in vec_push bugs/bug_use_after_free.c:21
    #2 ... in main bugs/bug_use_after_free.c:36
SUMMARY: AddressSanitizer: heap-use-after-free bugs/bug_use_after_free.c:45 in main
```

Three traces now: the access, who freed the block, and who allocated it. "Freed by … in
realloc" identifies the stale-alias trap of section 2.3 directly.

**Double free** (`bugs/bug_double_free.c`: a struct member whose ownership is undocumented, so
both the sender and `main` free it):

```text
==22532==ERROR: AddressSanitizer: attempting double-free on 0x502000000010 in thread T0:
    #0 ... in free
    #1 ... in main bugs/bug_double_free.c:31
0x502000000010 is located 0 bytes inside of 16-byte region [0x502000000010,0x502000000020)
freed by thread T0 here:
    #0 ... in free
    #1 ... in message_send bugs/bug_double_free.c:18
    #2 ... in main bugs/bug_double_free.c:30
previously allocated by thread T0 here:
    #0 ... in malloc
    #1 ... in main bugs/bug_double_free.c:24
SUMMARY: AddressSanitizer: double-free ... in free
```

**Invalid free** (`bugs/bug_invalid_free.c`: the pointer was advanced past leading spaces
before being freed):

```text
==22534==ERROR: AddressSanitizer: attempting free on address which was not malloc()-ed:
0x503000000043 in thread T0
    #0 ... in free
    #1 ... in main bugs/bug_invalid_free.c:25
0x503000000043 is located 3 bytes inside of 32-byte region [0x503000000040,0x503000000060)
allocated by thread T0 here:
    #0 ... in malloc
    #1 ... in main bugs/bug_invalid_free.c:14
SUMMARY: AddressSanitizer: bad-free ... in free
```

**Leak** (`bugs/bug_leak.c`: an early `return NULL` that skips the `free`). Leaks are found by
LeakSanitizer, which is part of ASan on Linux and runs when the process exits:

```text
==22530==ERROR: LeakSanitizer: detected memory leaks

Direct leak of 15 byte(s) in 2 object(s) allocated from:
    #0 ... in malloc
    #1 ... in shout bugs/bug_leak.c:17
    #2 ... in main bugs/bug_leak.c:34

SUMMARY: AddressSanitizer: 15 byte(s) leaked in 2 allocation(s).
```

It tells you where the leaked blocks were *allocated*, never where they should have been
freed. That part is your reasoning about ownership.

**Uninitialised read** (`bugs/bug_uninit_read.c`): ASan does **not** detect this class. The
address is valid; only the value is garbage. The ASan build of the demo printed
`valid sample: 42` and exited with status 0, while the plain build printed `sample rejected`:
one source, two behaviours, no diagnostic. The tools for this class are Valgrind (below) and
clang's MemorySanitizer (`-fsanitize=memory`, Linux only; not run for this chapter because
its runtime is not installed on the test machine). The compiler sometimes helps: gcc 13 at
`-O1` rejects this file with `-Wmaybe-uninitialized`, but at `-O0` it sees nothing.

### 5.2 Valgrind

Valgrind's Memcheck needs no recompilation: it runs the unmodified binary on a simulated CPU
and tracks, for every bit of memory, whether it is addressable and whether it has been
initialised. That costs a slowdown of 20 to 30 times, and it finds uninitialised reads. Real
output of `make run-bug-uninit-valgrind`, shortened:

```text
==10799== Conditional jump or move depends on uninitialised value(s)
==10799==    at 0x109214: main (bug_uninit_read.c:33)
...
==10799== ERROR SUMMARY: 1 errors from 1 contexts (suppressed: 0 from 0)
```

and of `valgrind --leak-check=full` on the leak demo:

```text
==10805== 15 bytes in 2 blocks are definitely lost in loss record 1 of 1
==10805==    at 0x4846828: malloc (in /usr/libexec/valgrind/vgpreload_memcheck-amd64-linux.so)
==10805==    by 0x1091F8: shout (bug_leak.c:17)
==10805==    by 0x109307: main (bug_leak.c:34)
```

Valgrind does not run on Apple Silicon macOS, and LeakSanitizer is not available with Apple's
clang there. Treat both as **investigation tools** on Linux (your server or VM), not as the
thing that makes your test suite pass or fail.

### 5.3 Counting allocations in tests

The portable way to make "no leaks" a test assertion needs no tool at all: route allocation
through wrappers that count. [`examples/cnt_alloc.c`](examples/cnt_alloc.c) wraps the four
functions, keeps a counter of live blocks, and can be told to fail the *n*-th request. With
that, two properties become ordinary assertions:

```c
/* examples/test_image.c (excerpt; comments abridged) */
for (long nth = 0; nth < allocations; nth++) {
    cnt_reset();
    cnt_fail_after(nth);            /* the nth attempt and all later ones return NULL */
    img = (struct image *)&img;     /* junk value: the function must overwrite it */
    EXPECT_EQ_INT(IMAGE_ERR_NOMEM, image_create("ok", 8, 8, &img));
    EXPECT_NULL(img);
    EXPECT_EQ_INT(0, cnt_live());   /* the cleanup path released the partial object */
}
```

This loop fails each of the function's three allocations in turn and proves that every
failure path reports the error and frees what it had. Failure paths are precisely the code
that never runs in normal testing. Requesting an absurd size is no substitute: while writing
this chapter, clang 18 at `-O1` removed an unused `calloc`/`free` pair altogether and
reported a request for `SIZE_MAX/2` elements as non-NULL, and ASan aborted the same request
instead of returning `NULL`.

The seam here is a set of wrapper functions. Alternatives are passing an allocator (a struct
of function pointers) into the module, or link-time interposition such as GNU ld's
`--wrap=malloc`, which the macOS linker does not offer.

## 6. Alternatives to the general heap

The general heap is hard because it promises everything: any size, any order of release. Each
alternative gives up one of those freedoms and gets determinism in return.

**Arena (bump) allocator.** Keep one pointer into a buffer; to allocate, round it up to the
required alignment, remember it, and advance it by the size. There is no per-object `free`:
everything is released at once by resetting the pointer.

```c
/* examples/arena.c (excerpt from arena_alloc; comments abridged) */
uintptr_t next = (uintptr_t)arena->base + arena->used;
size_t pad = (size_t)((align - (next & (align - 1u))) & (align - 1u));
size_t room = arena->capacity - arena->used;
if (pad > room || size > room - pad) {
    return NULL;                    /* written as subtractions so a huge size cannot wrap */
}
unsigned char *p = arena->base + arena->used + pad;
arena->used += pad + size;
```

Allocation is a handful of instructions with no search and no headers, and with no holes
there is nothing to fragment. It fits any workload with a clear phase: parse a configuration
at boot, build one response, process one frame, then discard the lot.

**Scratch (stack-like) allocator.** The same arena plus `mark`/`release`: save the position,
allocate temporaries, restore the position. It replaces the "malloc three temporaries and
free them before returning" pattern. `make run-arena` shows three work items reusing the same
bytes:

```text
line 0: 3 fields, first "temp" at offset 0, arena used 24
line 1: 4 fields, first "pressure" at offset 0, arena used 40
line 2: 3 fields, first "humidity" at offset 0, arena used 28
after the loop: used 0, peak 40 of 128 bytes
```

The recorded peak is how you size the buffer from measurement instead of guessing.

**Fixed-block pool.** Cut a buffer into $N$ equal blocks and keep the free ones on a list
whose links live inside the free blocks:

```text
 free_head
     |
     v
 +--------+   +--------+   +--------+   +--------+   +--------+
 | next --+-->| next --+-->|  USED  |   | next --+-->| next=0 |
 | (free) |   | (free) |   | (data) |   | (free) |   | (free) |
 +--------+   +--------+   +--------+   +--------+   +--------+
  block 0      block 1      block 2      block 3      block 4
```

Allocation pops the head; release pushes the block back. Both are $O(1)$ with no loop.
Because every block is interchangeable, **external fragmentation cannot occur**: if any block
is free, the next request succeeds. The cost is internal fragmentation (a 20-byte object in a
32-byte block wastes 12) and a fixed capacity you must size. If items arrive in bursts at rate
$r_{in}$ for a time $t_b$ while being consumed at rate $r_{out}$, the pool needs at least

$$N = \lceil (r_{in} - r_{out})\, t_b \rceil$$

blocks: 500 messages per second for 20 ms against a consumer that handles 100 per second
gives $(500 - 100) \times 0.02 = 8$ blocks, to which you add a margin and then *measure* the
low-water mark in the running system. Building this allocator is the lab.

**Slab allocator.** A set of pools, one per object *type*, that keeps freed objects in their
constructed state so the next allocation skips initialisation. Bonwick introduced it for the
SunOS kernel; the Linux kernel allocates its own structures this way (`kmem_cache_alloc`).

| Allocator | Sizes | Individual free | Allocation time | External fragmentation | Main cost |
|---|---|---|---|---|---|
| General heap | any | yes | varies with heap state | yes, history-dependent | unpredictability |
| Arena | any | no (reset all) | constant | none | lifetimes must end together |
| Scratch | any | LIFO only | constant | none | strict nesting |
| Fixed pool | one | yes | constant | none | wasted bytes per block; fixed count |
| Slab | one per cache | yes | constant | none within a cache | memory tied up per type |
| Static object | fixed at build | never | zero | none | no flexibility at all |

## 7. Dynamic memory in firmware

### 7.1 Why embedded and safety-critical code restricts the heap

Three properties of a general heap conflict with what firmware must guarantee.

**Fragmentation over long uptime.** A desktop program runs for minutes with gigabytes; a
sensor node runs for years on kilobytes. `examples/05_fragmentation_sim.c` runs a steady
mixed-size workload (small messages, occasional 1–3 KiB buffers) on the first-fit allocator
with a 64 KiB heap (`make run-frag`, real output):

```text
heap 65536 bytes, up to 240 live objects, probe request 4096 bytes

    step    used    free  holes  largest     F  failed  (frag)  probe
   50000   46352   19184     38     3856  0.80      83      83  FAILS
  100000   32768   32768     37    13088  0.60     169     169  fits
  150000   40896   24640     31    12208  0.50     245     245  fits
  200000   48928   16608     42     3408  0.79     316     316  FAILS
  250000   42112   23424     37    12496  0.47     380     380  fits
  300000   47168   18368     38     6784  0.63     424     424  fits
  350000   40656   24880     33    14592  0.41     503     503  fits
  400000   40032   25504     35    12416  0.51     557     557  fits
```

At step 50,000 there are 19,184 bytes free, almost five times the 4,096-byte probe, and the
probe would fail because the largest hole is 3,856 bytes. All 557 failed allocations happened
while the total free space was sufficient (the `(frag)` column). Whether a request succeeds
depends on the interleaving of everything before it, which you cannot test exhaustively.

**Non-deterministic timing.** The time of one `malloc` depends on the length and order of the
free lists at that instant. A control loop with a 1 ms deadline cannot contain an operation
whose worst case is unknown. Allocators with a constant bound exist (TLSF) but must be chosen
deliberately; the default `malloc` of your C library is not one of them.

**Failure handling.** If `malloc` returns `NULL` in the middle of a motor-control update there
is nobody to report it to and no good recovery. Every allocation site is a failure path that
must be designed and tested.

Two more hazards: the C library's `malloc` is generally **not safe to call from an interrupt
handler** (the handler may have interrupted `malloc` itself with the free list half-updated),
and under an RTOS it is thread-safe only if the port supplies locking (newlib calls
`__malloc_lock`/`__malloc_unlock`, which do nothing by default).

Hence the rules found in every serious coding standard. MISRA C:2012 Directive 4.12 says
dynamic memory allocation shall not be used, and Rule 21.3 bans the `<stdlib.h>` allocation
functions. NASA/JPL's "Power of Ten" rule 3 is the pragmatic version that most firmware teams
adopt: **do not allocate after initialisation.** Allocate everything you need once at
start-up (where a failure is immediate, reproducible and safe), never free, and the heap can
neither fragment nor fail later. An arena that is never reset implements that policy exactly;
so does FreeRTOS's `heap_1`.

```mermaid
flowchart TD
    A["A piece of data needs storage"] --> B{"Size and count known<br/>at build time?"}
    B -- yes --> C["static object or static array"]
    B -- no --> D{"Created once at start-up<br/>and kept forever?"}
    D -- yes --> E["init-time arena<br/>(allocate, never free)"]
    D -- no --> F{"All objects the same size<br/>(messages, nodes, events)?"}
    F -- yes --> G["fixed-block pool"]
    F -- no --> H{"Temporary: gone before the<br/>current job finishes?"}
    H -- yes --> I["scratch arena or the stack"]
    H -- no --> J["general heap: measure the<br/>worst case, handle NULL"]
```

### 7.2 Where the heap lives on a microcontroller

A microcontroller has no kernel and no `brk`. When you link against newlib (the C library
shipped with `arm-none-eabi-gcc`), its `malloc` obtains memory by calling a function **you**
provide: `_sbrk(increment)`, which must return the old end of the heap and move it up by
`increment` bytes. The conventional layout of RAM is:

```text
 0x20010000  _estack  +---------------------------+  initial stack pointer
                      |  stack (grows DOWN)       |
                      |            |              |
                      |            v              |
             _stack_limit - - - - - - - - - - - - -  lowest address the stack may reach
                      |                           |
                      |        free RAM           |
                      |            ^              |
                      |            |              |
                      |  heap (grows UP)          |  moved by _sbrk
             _end     +---------------------------+  first byte after .bss
                      |  .bss   zeroed globals    |
                      |  .data  initialised       |
 0x20000000           +---------------------------+  start of RAM
```

The heap grows up from the end of the static data; the stack grows down from the top of RAM.
**Nothing in the hardware separates them.** The only guard is a comparison inside `_sbrk`:

```c
/* examples/mcu/sbrk.c (excerpt from _sbrk; comments abridged) */
uintptr_t limit = (uintptr_t)&_stack_limit;
if (increment > 0 && (uintptr_t)increment > limit - (uintptr_t)previous) {
    errno = ENOMEM;
    return (void *)-1;      /* the documented failure value; malloc turns it into NULL */
}
heap_break = previous + increment;
return previous;
```

`_end` and `_stack_limit` are not variables but symbols defined by the linker script; only
their addresses mean anything (chapter 3.07). `examples/mcu/` is a complete bare-metal program
for QEMU's `lm3s6965evb` machine (Cortex-M3, 64 KiB of RAM) that calls `malloc(4096)` until it
fails. Real output of `make mcu`, first with the check:

```text
_end          heap starts here       = 0x20000060
_stack_limit  heap must stop here    = 0x2000F800
&marker       stack pointer (approx) = 0x2000FFCB
_estack       top of RAM             = 0x20010000

malloc(4096) #1  -> 0x20000068  heap break = 0x20001068
malloc(4096) #2  -> 0x20001070  heap break = 0x20002070
...
malloc(4096) #15 -> 0x2000E0D8  heap break = 0x2000F0D8
malloc(4096) #16 -> NULL        heap break stays at 0x2000F0D8

malloc reported failure: the firmware can handle it.
```

(Rows 3–14 are omitted here; QEMU also prints one line of its own, `Timer with period zero,
disabling`, from its model of the board.) Consecutive results are `0x1008` = 4,104 bytes
apart: 4,096 bytes of payload plus newlib-nano's 8 bytes of header and alignment per block.
The sixteenth request would move the break to `0x200100E0`, past `_stack_limit`, so `_sbrk`
refuses and `malloc` returns `NULL`.

Built with the naive `_sbrk` that many tutorials show, the one that never refuses
(`-DUNCHECKED_SBRK`), the same program ends differently:

```text
malloc(4096) #15 -> 0x2000E0D8  heap break = 0x2000F0D8
malloc(4096) #16 -> 0x2000F0E0  heap break = 0x200100E0

COLLISION: the heap break is above the stack pointer. malloc returned non-NULL,
but that block and the live stack are now the same bytes.
```

`malloc` reported success for a block that overlaps the stack and extends beyond the end of
RAM. On real hardware nothing would announce this: writing the block overwrites return
addresses, a deep call chain overwrites the block, and the device fails somewhere unrelated.
The collision also happens from the other side: a stack that grows deeper than expected
(recursion, a large local array, nested interrupts) runs down into the heap with no call to
`_sbrk` involved, so the check is necessary but not sufficient.

Practical rules: read the `_sbrk` your project links (vendor templates differ; ST's generated
`sysmem.c` checks against `_estack` minus a `_Min_Stack_Size` linker symbol); read the linker
map to see whether `malloc` is linked at all (`printf` can pull it in); under an RTOS prefer
the kernel's own allocator.

## Worked example

**Goal:** watch splitting, external fragmentation, coalescing and internal fragmentation
happen, as numbers, in an allocator small enough to read completely.

The allocator is [`examples/ffalloc.c`](examples/ffalloc.c) (interface in
[`ffalloc.h`](examples/ffalloc.h)): first fit, address-ordered free list, splitting, immediate
coalescing, over a buffer the caller supplies. The driver
[`examples/03_ffalloc_demo.c`](examples/03_ffalloc_demo.c) gives it a 512-byte static array
and prints the block map after each step.

```text
$ cd examples && make run-ffalloc
header = 16 bytes per block

1. after ff_init: one free block
    [  0..512) 512 bytes  free
    free 512 bytes in 1 block(s); largest request that fits: 496; check: ok

2. a=24, b=100, c=24, d=60 allocated: each split the free block
    [  0.. 48)  48 bytes  USED
    [ 48..176) 128 bytes  USED
    [176..224)  48 bytes  USED
    [224..304)  80 bytes  USED
    [304..512) 208 bytes  free
    free 208 bytes in 1 block(s); largest request that fits: 192; check: ok

3. b freed: a hole between a and c
    [  0.. 48)  48 bytes  USED
    [ 48..176) 128 bytes  free
    [176..224)  48 bytes  USED
    [224..304)  80 bytes  USED
    [304..512) 208 bytes  free
    free 336 bytes in 2 block(s); largest request that fits: 192; check: ok

4. e=120 does not fit the hole, so first fit takes it from the tail
    [  0.. 48)  48 bytes  USED
    [ 48..176) 128 bytes  free
    [176..224)  48 bytes  USED
    [224..304)  80 bytes  USED
    [304..448) 144 bytes  USED
    [448..512)  64 bytes  free
    free 192 bytes in 2 block(s); largest request that fits: 112; check: ok

5. ff_alloc(150) -> NULL with 192 bytes free: external fragmentation

6. c freed: it coalesces with the hole in front of it
    [  0.. 48)  48 bytes  USED
    [ 48..224) 176 bytes  free
    [224..304)  80 bytes  USED
    [304..448) 144 bytes  USED
    [448..512)  64 bytes  free
    free 240 bytes in 2 block(s); largest request that fits: 160; check: ok

7. the same ff_alloc(150) now succeeds (exact fit, no split)
    [  0.. 48)  48 bytes  USED
    [ 48..224) 176 bytes  USED
    [224..304)  80 bytes  USED
    [304..448) 144 bytes  USED
    [448..512)  64 bytes  free
    free 64 bytes in 1 block(s); largest request that fits: 48; check: ok

8. g=1: a 1-byte request costs a whole minimum block (internal fragmentation)
    [  0.. 48)  48 bytes  USED
    [ 48..224) 176 bytes  USED
    [224..304)  80 bytes  USED
    [304..448) 144 bytes  USED
    [448..480)  32 bytes  USED
    [480..512)  32 bytes  free
    free 32 bytes in 1 block(s); largest request that fits: 16; check: ok

9. ff_free(a) -> true, ff_free(a) again -> false (double free rejected)

10. everything freed: coalescing has rebuilt the single block
    [  0..512) 512 bytes  free
    free 512 bytes in 1 block(s); largest request that fits: 496; check: ok
```

Reading it (the numbers are for a 64-bit host, where the header and the alignment are both 16
bytes; on a 32-bit target they are 8 and every size changes):

- **Step 2, sizes.** A request for 24 bytes becomes a 48-byte block: 24 rounded up to 32, plus
  the 16-byte header. 100 becomes 112 + 16 = 128. The four requests total 208 bytes of payload
  and consume 304 bytes of heap.
- **Step 4, placement.** A 120-byte request needs a 144-byte block. The hole at offset 48 is
  128 bytes, so first fit moves on to the 208-byte tail and splits it.
- **Step 5, external fragmentation.** 150 bytes needs a 176-byte block. The heap has 192 free
  bytes, in pieces of 128 and 64: $F = 1 - 128/192 = 0.33$ and the request fails.
- **Step 6, coalescing.** Freeing `c` (offset 176) finds a free neighbour ending exactly at
  176, and the two become one 176-byte block. Fragmentation is about *which* blocks are free,
  not how many bytes.
- **Step 7.** The request that failed in step 5 now succeeds as an exact fit.
- **Step 8, internal fragmentation.** One byte costs 32.
- **Step 9.** The second `ff_free(a)` finds the used flag already clear and refuses. Standard
  `free` gives no such answer; it cannot return one.

The unit tests in [`examples/test_ffalloc.c`](examples/test_ffalloc.c) call `ff_check()`, which
walks the whole heap and verifies every structural invariant, after every operation of a
20,000-step random workload:

```text
$ make test
== test_ffalloc
...
[   ok   ] stress_random_alloc_free_keeps_invariants
16 tests, 457296 checks, 0 failed checks, 0 failed tests
== test_arena
...
6 tests, 25 checks, 0 failed checks, 0 failed tests
== test_image
...
6 tests, 47 checks, 0 failed checks, 0 failed tests
```

(Per-test `[   ok   ]` lines are replaced by `...` here.) The same tests pass with
`make SAN=1 test` and with `make CC=clang test`. To check that the tests mean something, the
backward-coalescing branch was disabled once: four tests failed; with the double-free check
removed, one failed.

## Common mistakes

1. **`p = realloc(p, n)`.**
   *Symptom:* memory use climbs under memory pressure, then a NULL dereference. *Cause:* on
   failure `realloc` returns `NULL` and leaves the old block allocated; the assignment
   destroys the only pointer to it. *Fix:* assign to a temporary; replace the original only on
   success. *Catch it earlier:* a fault-injection test (section 5.3) that fails the `realloc`
   and asserts the live count; `cppcheck` reports the pattern as `memleakOnRealloc`.

2. **Using a pointer into a block across a `realloc`.**
   *Symptom:* values written through the old pointer vanish, or other data is corrupted, for
   some sizes on some machines. *Cause:* `realloc` moved the block; the alias points at freed
   memory. *Fix:* keep an index instead of a pointer, or re-derive the pointer after anything
   that can grow the container. *Catch it earlier:* run the tests under ASan, whose allocator
   always moves on `realloc`.

3. **`malloc(sizeof(p))`, or `sizeof` of the wrong type.**
   *Symptom:* heap corruption that appears only when the struct grows past the size of a
   pointer. *Cause:* `sizeof(p)` is the size of the pointer, not of what it points to. *Fix:*
   `malloc(n * sizeof *p)`. *Catch it earlier:* ASan reports the first out-of-bounds write.

4. **Forgetting the terminator: `malloc(strlen(s))`.**
   *Symptom:* usually none; later, an abort inside an unrelated `free`. *Cause:* a string
   needs `strlen(s) + 1` bytes; the NUL lands in padding or in the next block's header.
   *Fix:* `+ 1`. *Catch it earlier:* ASan (`heap-buffer-overflow … 0 bytes after`); the plain
   build of `bug_heap_overflow.c` ran clean.

5. **Unchecked `count * size`.**
   *Symptom:* a crash or an exploitable overwrite on a large or hostile input. *Cause:* the
   multiplication wraps and `malloc` returns a block far smaller than the code assumes.
   *Fix:* `calloc(count, size)`, or test `count > SIZE_MAX / size` first. *Catch it earlier:*
   a unit test with `count = SIZE_MAX / size + 1`; treat every size from outside the program
   as hostile.

6. **Assuming fresh memory is zero.**
   *Symptom:* works in short tests; fails after the program has run for a while. *Cause:*
   pages newly obtained from the OS are zero, so early allocations happen to be zero-filled;
   recycled blocks are not. *Fix:* `calloc`, or initialise every field. *Catch it earlier:*
   Valgrind or MemorySanitizer; a debug allocator that fills new blocks with a non-zero
   pattern (exercise 11).

7. **Unwritten ownership.**
   *Symptom:* a leak if both sides assume the other frees; a double free if both free.
   *Cause:* a pointer crossed an API boundary with no statement of who owns it. *Fix:* state
   ownership in the header comment of every function and struct member that holds a heap
   pointer; pair every `_create` with a `_destroy`. *Catch it earlier:* ask "who frees this?"
   of every returned pointer in review; count allocations in every test.

8. **A `_sbrk` that never says no.**
   *Symptom:* random hard faults after the device has run for a while; behaviour changes when
   unrelated code changes stack depth. *Cause:* the heap grew into the stack (section 7.2).
   *Fix:* check against a stack limit in `_sbrk`; size heap and stack explicitly in the linker
   script. *Catch it earlier:* read your project's `_sbrk`; log the heap high-water mark; fill
   the stack with a known pattern at start-up and measure how much survives.

## In industry

- **General-purpose allocators.** glibc's allocator (ptmalloc2), jemalloc, tcmalloc and musl's
  mallocng are segregated-fit designs, most with per-thread caches. They share the properties
  in section 3 and differ in overhead, fragmentation and scaling across threads.
- **Kernels** do not use one heap. Linux has the slab layer (`kmem_cache_alloc`, with
  `kmalloc` on top) and `mempool` for allocations that must not fail; kernel code uses the
  goto-cleanup style throughout.
- **RTOSes.** FreeRTOS ships five heap implementations and you pick one at build time:
  `heap_1` (allocate only, never free), `heap_2` (legacy best fit without coalescing),
  `heap_3` (wraps the C library's `malloc`), `heap_4` (first fit with coalescing, the design
  of this chapter's worked example) and `heap_5` (`heap_4` across several memory regions). It
  can also run with fully static allocation (`configSUPPORT_STATIC_ALLOCATION`,
  `xTaskCreateStatic`). Zephyr provides `k_mem_slab` for fixed-size blocks and `k_heap` for
  variable sizes.
- **ESP-IDF** (your ESP32 boards) has a capability-aware heap (`heap_caps_malloc`) built on
  TLSF and exposes the numbers of section 3.5 at run time: `heap_caps_get_free_size`,
  `heap_caps_get_largest_free_block`, `heap_caps_get_minimum_free_size`.
- **Network stacks and servers.** lwIP takes its protocol control blocks and packet buffers
  from fixed pools (`memp`); nginx and the Apache Portable Runtime allocate everything
  belonging to one request from a per-request pool and release it in one operation.
- **Standards.** MISRA C:2012 (Dir 4.12, Rule 21.3) and the JPL "Power of Ten" rules are the
  usual source of a project's allocation policy. Expect an embedded interviewer to ask whether
  and why your firmware uses `malloc`.
- **Tools professionals run.** ASan and UBSan on every CI test run; Valgrind for uninitialised
  reads and for binaries that cannot be rebuilt; Valgrind's Massif or `heaptrack` to see
  *where memory goes*; `cppcheck` and `clang-tidy` for static leak detection; on firmware, the
  linker map and `arm-none-eabi-nm` to prove what is and is not linked.

## Reading the documentation

- **The C standard, section 7.22.3 "Memory management functions"** (C11; the free working
  draft is WG14 document N1570). It is two pages. The opening paragraph defines alignment and
  zero-size behaviour for all the functions at once; subsections 7.22.3.1–7.22.3.5
  (`aligned_alloc`, `calloc`, `free`, `malloc`, `realloc`) each have a "Description" and a
  "Returns" paragraph. Read `realloc` and `free` word for word once. `max_align_t` is in
  section 7.19 (`<stddef.h>`); the rule that a pointer becomes indeterminate when its object's
  lifetime ends is in section 6.2.4.
- **cppreference, "Dynamic memory management" (C section).** The fastest lookup; each page
  notes what changed in C11, C17 and C23, including the `realloc(p, 0)` history.
- **`malloc(3)` in the Linux man-pages.** DESCRIPTION has the contracts, RETURN VALUE and
  ERRORS the failure reporting, and NOTES explains overcommit, the `mmap` threshold and thread
  arenas. `mallopt(3)` documents `M_MMAP_THRESHOLD` and `M_TRIM_THRESHOLD`; `brk(2)` and
  `mmap(2)` the system calls underneath. The number in parentheses is the manual section:
  2 is system calls, 3 is library functions.
- **newlib documentation, chapter "System Calls".** It lists the stub functions a bare-metal
  port must provide and gives a minimal `sbrk`. Then open your own project's implementation
  (often `syscalls.c` or `sysmem.c`) and its linker script and find three symbols: heap start,
  stack top, and the limit between them.
- **Your linker map file** (`-Wl,-Map=out.map`). Search it for `malloc` to see whether the
  allocator is linked and which object pulled it in, and for `_end` or `end` to see where the
  heap starts.
- **FreeRTOS documentation, "Memory Management".** One page describing `heap_1` to `heap_5`,
  when to choose each, and the configuration constants.
- **Clang's AddressSanitizer page and the Valgrind Quick Start.** Both are short. The ASan
  page lists what is detected and the run-time options (`ASAN_OPTIONS`); the Memcheck manual
  explains every message Valgrind can print.

## Practical lab

In [the lab](lab.md) you implement a fixed-block memory pool whose free list is threaded
through the blocks themselves: `pool_init`, `pool_alloc`, `pool_free` with rejection of
foreign, misaligned and already-free pointers, and a low-water mark. The skeleton in `lab/`
builds and fails 14 of 16 tests; the tests, a sanitizer build and a check that your object
file does not reference `malloc` tell you when you are done. Allow one to three hours.

## Exercises

[exercises.md](exercises.md) has eleven exercises, from classifying the behaviour of one-line
snippets, through tracing a first-fit heap by hand and reading a sanitizer report, to
implementing `realloc` for the worked-example allocator and writing a small debugging
allocator. Worked solutions are kept separately in `solutions/` — attempt each exercise
before opening them.

## Knowledge check

[quiz.yaml](quiz.yaml) has 14 questions. Run it with `eng quiz tb-1-04-dynamic-memory-management`.
The flashcard deck is [flashcards.yaml](flashcards.yaml).

## Interview questions

Model answers, key points and follow-ups are in [interview.yaml](interview.yaml).

1. What is wrong with `p = realloc(p, n);`, and how do you write it correctly?
2. What happens inside `malloc` and `free`? How does `free` know the size?
3. Internal versus external fragmentation: what is the difference, and can a C allocator
   eliminate the external kind?
4. Why do many embedded projects forbid `malloc`, and what do they use instead?
5. Implement `aligned_malloc(alignment, size)` and `aligned_free` using only `malloc`/`free`.
6. Design a fixed-size block pool. How would you make it usable from an interrupt handler?
7. On a bare-metal Cortex-M with newlib, where is the heap, and what happens when it meets the
   stack?
8. A long-running service's memory use keeps growing. How do you find out whether it is a leak
   and where it is?

## Summary

- `malloc` returns uninitialised, maximally aligned memory or `NULL`; `calloc` zeroes and
  checks the size multiplication; `realloc` either succeeds and invalidates every old pointer
  or fails and leaves the old block alive; `free` accepts `NULL`, and otherwise the exact
  pointer, exactly once.
- Never write `p = realloc(p, n)`; never trust `count * size` unchecked; never rely on
  `malloc(0)` or on fresh memory being zero.
- An allocator keeps a header in front of every block and a list of free blocks; it splits on
  allocation and coalesces on free. Per-block overhead, the damage done by a one-byte
  overflow, and the exact-pointer rule all follow from that layout.
- Internal fragmentation is waste inside blocks; external fragmentation is free memory in
  pieces too small to use. A non-moving allocator cannot prevent the second.
- `free` returns memory to the allocator, rarely to the operating system.
- Every block has one owner. Write ownership into the API, pair every create with a destroy,
  and give each function one cleanup path.
- Four of six deliberately broken programs ran "correctly" without tools. Test under
  AddressSanitizer, use Valgrind for uninitialised reads, and count allocations with fault
  injection so leak and failure-path checks work on every platform.
- Arenas, scratch allocators and fixed-block pools trade flexibility for constant-time
  operations and no external fragmentation. The standard firmware policy: static where
  possible, allocate at initialisation only, pools for run-time objects.
- On a microcontroller the heap grows up from `_end` under the control of `_sbrk`, towards a
  stack growing down, with no hardware between them.

## References

- ISO/IEC 9899:2011 (C11), sections 6.2.4, 7.19 and 7.22.3. Free working draft: WG14 N1570,
  <https://www.open-std.org/jtc1/sc22/wg14/www/docs/n1570.pdf>.
- cppreference, "Dynamic memory management" (C): <https://en.cppreference.com/w/c/memory>.
- Linux man-pages: `malloc(3)` <https://man7.org/linux/man-pages/man3/malloc.3.html>,
  `mallopt(3)` <https://man7.org/linux/man-pages/man3/mallopt.3.html>,
  `malloc_trim(3)` <https://man7.org/linux/man-pages/man3/malloc_trim.3.html>,
  `posix_memalign(3)` <https://man7.org/linux/man-pages/man3/posix_memalign.3.html>,
  `brk(2)` <https://man7.org/linux/man-pages/man2/brk.2.html>,
  `mmap(2)` <https://man7.org/linux/man-pages/man2/mmap.2.html>.
- Kernighan & Ritchie, *The C Programming Language*, 2nd ed., section 8.7 "Example — A Storage
  Allocator" (the ancestor of this chapter's worked example) and section 5.4.
- Bryant & O'Hallaron, *Computer Systems: A Programmer's Perspective*, 3rd ed., chapter 9,
  sections 9.9 "Dynamic Memory Allocation" and 9.11 "Common Memory-Related Bugs in C Programs".
- Arpaci-Dusseau, *Operating Systems: Three Easy Pieces*, chapters "Interlude: Memory API"
  <https://pages.cs.wisc.edu/~remzi/OSTEP/vm-api.pdf> and "Free-Space Management"
  <https://pages.cs.wisc.edu/~remzi/OSTEP/vm-freespace.pdf>.
- Kerrisk, *The Linux Programming Interface*, chapter 7 "Memory Allocation".
- Wilson, Johnstone, Neely, Boles, "Dynamic Storage Allocation: A Survey and Critical Review",
  International Workshop on Memory Management, 1995.
- Bonwick, "The Slab Allocator: An Object-Caching Kernel Memory Allocator", USENIX Summer
  1994 Technical Conference.
- Masmano, Ripoll, Crespo, Real, "TLSF: A New Dynamic Memory Allocator for Real-Time Systems",
  Euromicro Conference on Real-Time Systems, 2004.
- Holzmann, "The Power of Ten — Rules for Developing Safety-Critical Code", IEEE Computer,
  June 2006.
- MISRA C:2012, *Guidelines for the use of the C language in critical systems*, Directive 4.12
  and Rule 21.3 (commercial document; cited by title).
- Clang documentation: AddressSanitizer <https://clang.llvm.org/docs/AddressSanitizer.html>,
  LeakSanitizer <https://clang.llvm.org/docs/LeakSanitizer.html>, MemorySanitizer
  <https://clang.llvm.org/docs/MemorySanitizer.html>.
- GCC manual, "Program Instrumentation Options":
  <https://gcc.gnu.org/onlinedocs/gcc/Instrumentation-Options.html>.
- Valgrind: Quick Start <https://valgrind.org/docs/manual/quick-start.html> and the Memcheck
  manual <https://valgrind.org/docs/manual/mc-manual.html>.
- newlib, *The Red Hat newlib C Library* documentation, chapter "System Calls" (cited by
  title).
- FreeRTOS documentation, "Memory Management" (heap_1 … heap_5), <https://www.freertos.org>
  (cited by title).
- ESP-IDF Programming Guide, "Heap Memory Allocation":
  <https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-reference/system/mem_alloc.html>.
- Zephyr Project documentation, "Memory Slabs":
  <https://docs.zephyrproject.org/latest/kernel/memory_management/slabs.html>.

Measured facts in this chapter (glibc usable sizes, the `brk`/`mmap` split, tool and QEMU
output, the cppcheck 2.13 message id) come from Linux x86-64 with glibc 2.39, gcc 13.3,
Valgrind 3.22, arm-none-eabi-gcc 13.2 and QEMU 8.2: properties of those versions, not
guarantees. The description of ST's generated `sysmem.c`, and the statements about FreeRTOS,
Zephyr, ESP-IDF, lwIP and nginx internals, were not re-checked against their sources while
writing (unverified).

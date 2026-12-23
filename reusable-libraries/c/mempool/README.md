---
id: lib-c-mempool
title: eos_mempool - fixed-size block allocator
type: doc
domain: c
tags: [library, memory, allocator, firmware, fragmentation]
verified: "make test, make SAN=1 test, make CC=clang test, make TSAN=1 test passed on Linux x86-64 (gcc 13.3, clang 18.1) and Cortex-M4 compile-only with arm-none-eabi-gcc 13.2 on 2026-12-23; not run on hardware"
updated: 2026-12-23
---

# eos_mempool - fixed-size block allocator over a caller-supplied buffer

**What it is.** A pool that cuts your buffer into equal blocks and hands them out in O(1), with
validated `free`, double-free detection, usage counters, optional poisoning of freed blocks and
optional lock callbacks. No heap. Needs only freestanding headers and `memset`.

**What it is not.** Not a general-purpose `malloc`: one block size per pool, no resizing, no
contiguous multi-block allocation. Not thread-safe or interrupt-safe until you install a lock.

## Why fixed-block pools are the usual firmware answer to fragmentation

A general heap serves requests of any size. Allocate and free mixed sizes for long enough and the
free memory ends up in pieces between live objects:

```text
[used][ free 40 ][used][ free 24 ][used][ free 40 ]     104 bytes free, a 64-byte request fails
```

This is *external fragmentation*. It depends on the history of allocations, so it can appear after
weeks of uptime and never in a bench test. A desktop process can get more pages from the kernel or
be restarted; a microcontroller with a fixed amount of RAM cannot. A general heap's search time
also depends on that history, which makes worst-case timing hard to state.

A pool removes both problems by giving up flexibility. Every block has the same size, so **any free
block satisfies any request**: if the free count is above zero, allocation succeeds, whatever the
history. Allocation is "pop the head of a list", release is "push". The list links are stored inside
the free blocks, so the list needs no memory of its own:

```text
free_head -> [next|....] -> [next|....] -> [NULL|....]      (allocated blocks are not on the list)
```

The price:

| Tradeoff | Consequence |
|---|---|
| Internal fragmentation | a 9-byte message in a 16- or 32-byte block wastes the rest |
| Capacity fixed per size | pool A can be empty while pool B sits idle; RAM is not shared between them |
| You must size it | measure `high_water` under worst-case load and add margin |
| Exhaustion is still possible | a leak or a burst empties the pool; decide what the caller does on NULL |

Several sizes means several pools (small, medium, large). Alternatives worth knowing: static arrays
(when the count and owner are known at build time), a ring buffer (when release order equals
allocation order), an arena or stack allocator (when everything is released at once), and
general-purpose heaps with bounded-time algorithms such as TLSF (when sizes really do vary).

## Quick start

```c
#include <string.h>
#include "eos/mempool.h"

typedef struct { uint16_t id; uint8_t payload[20]; } msg_t;

static alignas(max_align_t) unsigned char storage[EOS_MEMPOOL_BUFFER_SIZE(sizeof(msg_t), 16)];
static eos_mempool_t pool;

int main(void)
{
    if (eos_mempool_init(&pool, storage, sizeof storage, sizeof(msg_t)) != EOS_OK) { return 1; }
    msg_t *m = eos_mempool_alloc(&pool);          /* NULL when the pool is exhausted */
    if (m == NULL) { return 1; }
    memset(m, 0, sizeof *m);
    return (eos_mempool_free(&pool, m) == EOS_OK) ? 0 : 1;
}
```

Full example: `examples/mempool_demo.c` (`make && ./build/mempool_demo`).

### Sharing a pool with an interrupt handler

Install a lock that saves the interrupt state and restores it, so that nesting works. This fragment
uses the CMSIS intrinsics for Cortex-M; it was compiled, not run:

```c
#include "cmsis_compiler.h"
#include "eos/mempool.h"

static uintptr_t irq_lock(void *ctx)
{
    (void)ctx;
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    return primask;
}

static void irq_unlock(void *ctx, uintptr_t key)
{
    (void)ctx;
    __set_PRIMASK((uint32_t)key);
}

eos_status_t pool_protect(eos_mempool_t *pool)
{
    return eos_mempool_set_lock(pool, irq_lock, irq_unlock, NULL);
}
```

For threads, `lock` takes a mutex and returns 0; see `tests/test_mempool_threads.c`.

## Block size and alignment

The requested size is raised to at least `sizeof(void *)` (a free block must hold the link) and
rounded up to a multiple of `alignof(max_align_t)`, so every block is suitably aligned for any
standard type. The first block is aligned even if your buffer is not.

| Requested | Cortex-M4 (align 8) | x86-64 (align 16) |
|---|---|---|
| 1 | 8 | 16 |
| 9 | 16 | 16 |
| 20 | 24 | 32 |

`EOS_MEMPOOL_BUFFER_SIZE(size, count)` yields exactly `count` blocks **if the buffer is aligned**.
Read `eos_mempool_capacity()` for the real number.

## API summary

| Function | Purpose | Complexity | ISR-safe? |
|---|---|---|---|
| `eos_mempool_init` | build the pool in a buffer | O(capacity) | no: call before sharing |
| `eos_mempool_set_lock` | install or remove lock callbacks | O(1) | no: call before sharing |
| `eos_mempool_alloc` | take a block, NULL if none | O(1); O(block) with poison | yes, with an IRQ-masking lock |
| `eos_mempool_free` | validate and return a block | O(1); O(block) with poison | yes, with an IRQ-masking lock |
| `eos_mempool_owns` | is this a block start address? | O(1) | yes |
| `eos_mempool_block_size`, `_capacity` | geometry | O(1) | yes |
| `eos_mempool_get_stats`, `_reset_stats` | counters, high-water mark | O(1) | yes, with an IRQ-masking lock |
| `eos_mempool_check` | verify all invariants | O(capacity) | do not: long critical section |
| `eos_mempool_features` | what the library was built with | O(1) | yes |

`free` errors: `EOS_ERR_ARG` (NULL), `EOS_ERR_RANGE` (not in this pool), `EOS_ERR_NOT_FOUND`
(inside a block, not at its start), `EOS_ERR_STATE` (not currently allocated).

## Compile-time options

| Macro | Default | Effect and cost |
|---|---|---|
| `EOS_MEMPOOL_DOUBLE_FREE_CHECK` | 1 | 1 bit of the buffer per block and 182 bytes of Cortex-M4 code (782 vs 600) |
| `EOS_MEMPOOL_POISON` | 0 | fills freed blocks, verifies on alloc; O(block) per call, 94-132 bytes of Cortex-M4 code |
| `EOS_MEMPOOL_POISON_BYTE` | `0xDD` | fill value |

Set them for the library **and** its users (`target_compile_definitions(eos_mempool PUBLIC ...)`),
and compare `eos_mempool_features()` with your own macros at start-up if in doubt.

## Design rationale

* **Intrusive free list** instead of an index array: no extra RAM, O(1) both ways. The cost is that
  a stray write into a freed block can damage the list.
* **Separate bitmap** for double-free detection instead of a header or magic number in each block:
  1 bit instead of several aligned bytes, and user data cannot forge it.
* **Errors are reported, not asserted**: a bad `free` changes nothing but the `free_errors` counter,
  and the caller decides whether that is fatal.
* **Lock callbacks** instead of built-in mutex or interrupt code: the library stays chip- and
  OS-independent. The key returned by `lock` lets interrupt masking nest correctly.
* **Poisoned pools refuse a damaged block** instead of skipping it, so the fault stays visible.

## Memory and performance

RAM: `eos_mempool_t` is 52 bytes on Cortex-M4 and 96 on x86-64 (measured from symbol sizes with
`nm -S`), plus the buffer you supply (blocks, bitmap, up to `alignment - 1` bytes of padding).

Code size of `mempool.o`, `.text` as reported by `size`:

| Configuration | Cortex-M4 `-Os` | x86-64 `-Os` |
|---|---|---|
| default (check on, poison off) | 782 | 1759 |
| poison on | 914 | not measured |
| check off | 600 | not measured |
| check off, poison on | 694 | not measured |

```sh
# from reusable-libraries/c
arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -std=c11 -Os -ffreestanding -Wall -Wextra -Werror \
  -Imempool/include -Icommon/include -c mempool/src/mempool.c -o /tmp/m.o && arm-none-eabi-size /tmp/m.o
gcc -std=c11 -Os -Imempool/include -Icommon/include -c mempool/src/mempool.c -o /tmp/h.o && size /tmp/h.o
```

The only undefined symbol in the Cortex-M4 object is `memset`, which your runtime must provide.
Execution time was not measured.

## Concurrency and interrupt safety

Without a lock: one execution context only. With one: alloc, free, the statistics calls and check
each run inside a single lock/unlock pair. With poisoning, the critical section grows with the block
size, which adds to interrupt latency under an IRQ-masking lock. The geometry queries and `owns` read
only fields fixed at init. The lock protects the pool, not the contents of a block: handing a block
to another context is your synchronization problem.

## Limitations

* **Double free after reuse is not detectable.** If A frees `p`, B is then given `p`, and A frees it
  again, the second free looks valid and releases B's block.
* With the check off, a double free is caught only when nothing is allocated; otherwise it corrupts
  the list (`eos_mempool_check` can report this afterwards).
* Poisoning catches writes after free, not reads. It misses a write of the poison value, and a write
  to the link bytes that happens to leave NULL or another free block's address (writing zeros does
  this); `eos_mempool_check` then reports a list of the wrong length.
* Nothing stops a write past the end of a block; it lands in the neighbour.
* No alignment stricter than `max_align_t` (for example a cache line for DMA).
* Storage declared as `unsigned char[]` and used for other types relies on GCC/Clang behaviour, not
  on a strict reading of the C aliasing rule (comment in `src/mempool.c`).
* Do not copy the pool object or re-initialize it while blocks are outstanding.

## Verification

Run on Linux x86-64, 2026-12-23, all passed:

* `make test`, `make SAN=1 test`, `make CC=clang test`, `make TSAN=1 test` (from a clean tree): 5
  test programs (four option combinations plus the threaded test), including a fixed-seed
  randomized test against a model.
* Cortex-M4 freestanding compile of all four option combinations with `-Werror` (compile only).
* `examples/mempool_demo.c` run; `include/eos/mempool.h` syntax-checked as C++20.

Not run on hardware or an emulator. Not built on macOS or arm64.

## Related

Textbook: `tb-1-03-memory-model-stack-heap-static`, `tb-1-04-dynamic-memory-management`,
`tb-4-05-interrupts-and-exceptions`. Libraries: `../common/`, `../error/`, `../ringbuf/`.

## Licence

MIT - see the repository `LICENSE`.

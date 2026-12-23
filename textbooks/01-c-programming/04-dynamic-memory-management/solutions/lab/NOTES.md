# Lab 1.04 — reference solution notes

Read this after your own `pool.c` passes `make test`, `make test CC=clang` and
`make test SAN=1`. The reference is [`pool.c`](pool.c); it is tested by the lab's own
Makefile and tests (`make test` in this directory).

## What was run

On Linux x86-64 with gcc 13.3 and clang 18.1:

| Command (in `solutions/lab/`) | Result |
|---|---|
| `make test` | 16 tests, 121,329 checks, 0 failed |
| `make test CC=clang` | 16 tests, 121,329 checks, 0 failed |
| `make test SAN=1` (gcc) | 16 tests, 121,329 checks, 0 failed, no sanitizer report |
| `make test` in `lab/` (the skeleton) | 14 of 16 tests fail, `make` exits non-zero |

The test program was also built out of tree at `-O2` and `-O3` with both compilers (strict
aliasing enabled) and passed. `make test CC=clang SAN=1` was **not** run: the clang sanitizer
runtime is not installed on the machine used. Nothing was run on macOS or on a
microcontroller.

To check that the tests can fail for the right reasons, the reference was broken on purpose
in six ways and the tests re-run (gcc, `-O1`):

| Deliberate defect | Failing tests |
|---|---|
| double-free check compiled out (`-DPOOL_CHECK_DOUBLE_FREE=0`) | 2 |
| low-water mark never updated | 1 |
| `POOL_ERR_RANGE` returned where `POOL_ERR_ALIGN` is required | 1 |
| buffer start not aligned (`skip = 0`) | 1 |
| freed block's link set to `NULL` instead of the old head | 5 |
| minimum block size `sizeof(void *)` not enforced | **0** |

The last row is honest: on this platform `POOL_ALIGN` (16) is larger than `sizeof(void *)`
(8), so rounding up to the alignment already guarantees room for the link and no test can
tell the difference. See Q2.

## Design decisions

**The link is the first `sizeof(void *)` bytes of a free block.** An allocated block holds
only the caller's data (R3.1), so the link exists only while the block is free. Nothing else
is stored per block.

**Links are read and written with `memcpy`.** The obvious code declares
`struct node { struct node *next; }` and writes `((struct node *)block)->next`. That is what
most pool allocators in the wild do. Strictly, though, the caller's buffer is an object with
its own declared type (an array of `unsigned char`, or in the tests an array of
`max_align_t`), and C11 6.5p7 does not permit accessing it through an lvalue of an unrelated
struct type. Compilers that optimise on that rule (`-fstrict-aliasing`, on by default from
`-O2`) are entitled to assume the two kinds of access do not touch the same memory. `memcpy`
of a pointer-sized object is always permitted and compiles to one load or store, so the
strictly conforming version costs nothing. An earlier version of this reference used the
struct cast; it too passed every test at `-O1` with both compilers (higher levels were not
tried for that version). The `memcpy` form is preferred because "it passed" is not an
argument about undefined behaviour.

(The chapter's teaching allocator, `examples/ffalloc.c`, does use header structs inside the
caller's buffer, as `malloc` implementations do. A general allocator has little choice; here
there was one.)

**The range check uses `uintptr_t`.** `pool_free` may be handed any pointer, including one
into an unrelated object. Comparing unrelated pointers with `<` is undefined (C11 6.5.8p5);
converting both to `uintptr_t` and comparing integers is implementation-defined and does what
you expect on every flat-address-space platform this repository targets (R4.4).

**The order of the checks is the order of what they need.** The alignment check computes
`(addr - lo) % block_size`, which is only meaningful once the address is known to be inside
the block area; the double-free check dereferences blocks, which is only safe once the
pointer is known to be a block start.

**Overflow before rounding.** `round_up` adds `POOL_ALIGN - 1` first. For
`block_size = SIZE_MAX` that addition wraps to a small number, the "rounded" size becomes 0,
and the capacity computation divides by zero ("Floating point exception" on x86). The
reference compares against `SIZE_MAX - (POOL_ALIGN - 1)` before adding.

**A fresh pool is threaded front to back** so that it hands out ascending addresses (R2.3).
This is not only cosmetic: memory dumps of a pool that has never been exhausted are much
easier to read when block *i* was the *i*-th allocation.

## Answers to the lab questions

**Q1 — cost of `pool_free`.** `pool_alloc` is O(1). `pool_free` is O(number of free blocks),
because requirement R4.1 demands that a block which is already free be reported, and the
only record of "free" in this design is membership of the free list, so the list is walked.
For the pool sizes this allocator is meant for (tens to a few hundred blocks) that is a
bounded, small cost, and the bound is known: `capacity` iterations. To make it constant you
either give up the check (`-DPOOL_CHECK_DOUBLE_FREE=0`, which a release build may reasonably
do after the debug build has run clean for long enough) or add one bit of state per block: a
bitmap of `capacity` bits supplied by the caller, set in `pool_alloc` and cleared in
`pool_free`. A magic value written into freed blocks is *not* a correct substitute: the
caller's own data in an allocated block may happen to contain it.

**Q2 — the `sizeof(void *)` minimum.** On x86-64 Linux `POOL_ALIGN` is 16 and a pointer is 8
bytes, so every effective block size is at least 16 and the minimum never changes anything.
On 32-bit Arm, `POOL_ALIGN` is 8 and a pointer 4: again no difference. It matters only if the
alignment were smaller than a pointer: with `POOL_ALIGN` = 4 on a 64-bit machine, a requested
block size of 1 to 4 would round to 4, too small for an 8-byte link, and `pool_init` would
write each link across the boundary into the next block. The requirement is there so that
the code is correct by construction instead of by coincidence of two platform constants.

**Q3 — the arithmetic.** Buffer of 500 bytes at an address ending in `0x8`, requested block
size 24, 8-byte pointers.

| | `POOL_ALIGN` = 16 | `POOL_ALIGN` = 8 |
|---|---|---|
| effective block size | `round_up(24, 16)` = 32 | `round_up(24, 8)` = 24 |
| bytes skipped to block 0 | 8 | 0 |
| bytes available | 492 | 500 |
| capacity | `492 / 32` = 15 | `500 / 24` = 20 |
| bytes used by blocks | 480 | 480 |
| bytes never used | 8 + 12 = 20 | 20 |

The same 480 bytes are usable in both cases, but as 15 blocks or as 20: the coarser alignment
costs a quarter of the capacity for this block size. That is internal fragmentation decided
by one constant, and the reason some firmware pools take the alignment as a parameter.

**Q4 — sharing with an interrupt handler.** In `pool_alloc` the critical region is from
reading `pool->free_head` to storing the new head (and the two counter updates). Suppose a
task has read the head `A` and the link stored in it, `B`, and is interrupted before storing
`B` as the new head. The handler allocates `A` (head becomes `B`) and perhaps `B` too. The
task resumes, stores `B` as the head and returns `A`: now `A` has two owners and the pool
will hand out `B` again although it is allocated. In `pool_free` the region is from reading
the head to storing the freed block as the new head; an interruption there can lose a block
(a leak) or, with the double-free walk, follow a list that is being changed. On a single-core
Cortex-M the fix is to disable interrupts around those few statements and restore the
previous state afterwards (save and restore `PRIMASK`, or raise `BASEPRI` to the highest
priority that uses the pool). A mutex is not usable because an interrupt handler cannot block
waiting for the task that holds it. With the double-free walk enabled the region in
`pool_free` is no longer a few instructions, which is another reason to replace the walk by a
bitmap in such a build.

**Q5 — writing to a freed block.** The first 8 bytes of a free block are its link. Writing
there replaces the address of the next free block with the caller's data. Nothing happens at
that moment. Later, when that block reaches the head of the list and is allocated,
`pool_alloc` copies the corrupted link into `free_head`; the *following* `pool_alloc` returns
that garbage value as a "block" (or crashes reading the link at that address). None of the
reference's checks reports it: `pool_free` validates the pointer it is given, not the
contents of the list. `free_count` no longer matches the real length of the list, which is a
cheap consistency check a debug build can perform (walk the list, verify each node is a block
start inside the area, compare the length with `free_count`), and poisoning freed blocks
(extension 3) detects writes beyond the link. This is the pool's version of the
use-after-free in section 5 of the chapter, with the same lesson: the damage is noticed far
from its cause.

## Extensions — pointers, not solutions

- **Constant-time double-free detection:** one bit per block in caller-supplied storage,
  `(capacity + 7) / 8` bytes. `pool_init` needs two more parameters and a new failure case.
- **Interrupt-safe variant:** the lock must cover the read-modify-write of `free_head`
  together with the counters, and nothing else. Do not hold it while the caller uses the
  block.
- **Poisoning** detects write-after-free (beyond the link bytes) at the next allocation of
  that block, at the cost of a `memset` per free and a scan per allocation, both O(block
  size) and therefore still constant for a given pool.
- **Size classes:** `free(ptr)` can find the pool from the address alone if each pool's block
  area is a known address range. That is the range check you already wrote.

---
id: tb-1-04-dynamic-memory-management-lab
title: "Lab — A fixed-block memory pool"
type: lab
domain: c
tags: [lab, memory-pool, free-list, allocator, firmware]
difficulty: 3
prerequisites: [tb-1-04-dynamic-memory-management]
verified: "skeleton builds without warnings and FAILS make test (14 of 16 tests fail); reference solution in solutions/lab PASSES make test (16 tests) with gcc 13.3 and clang 18.1 on Linux x86-64, and with gcc under SAN=1; clang SAN=1 not run (sanitizer runtime not installed); not built on macOS; not run on a microcontroller"
updated: 2026-12-22
---

# Lab — A fixed-block memory pool

**Time:** 1–3 hours. **Platform:** host (Linux or macOS), C11, no hardware.

A fixed-block pool is the allocator that firmware uses where a general heap is not allowed:
message buffers, queue nodes, connection objects. It hands out blocks of one size from a
buffer you give it, in constant time, and it cannot fragment. In this lab you write one that
you could drop into a real project: it validates what it is given, it tells the caller
exactly what went wrong when a block is returned incorrectly, and it records how close it
came to running out.

The free blocks are kept on a singly linked list whose links are stored **inside the free
blocks themselves** (section 6 of [the chapter](README.md) has the picture). The pool
therefore needs no memory beyond the caller's buffer and one small control structure.

This document states requirements and acceptance criteria. It does not tell you how to write
the code.

## What you are given

```text
lab/
  pool.h        the interface and the status codes   (do not change signatures or values)
  pool.c        skeleton: stubs with TODO(lab) markers        <- you write this
  test_pool.c   16 acceptance tests, named after the requirements below   (do not edit)
  Makefile      make, make test, make clean; CC=clang, SAN=1
```

The tests use the repository's single-header framework,
`reusable-libraries/c/test-framework/utest.h`; the Makefile already points at it. You may add
members to `struct pool` if your design needs them.

## Setup

```sh
cd textbooks/01-c-programming/04-dynamic-memory-management/lab
make test
```

The skeleton compiles without warnings and **14 of the 16 tests fail** (the two that pass
only check that bad arguments are rejected, which stubs that always report failure happen to
do). The run ends with

```text
16 tests, 26 checks, 14 failed checks, 14 failed tests
make: *** [Makefile:49: test] Error 1
```

That is your starting point. Read `pool.h` completely before writing code.

## Requirements

Terms: `POOL_ALIGN` is `alignof(max_align_t)`. `round_up(n, m)` is the smallest multiple of
`m` that is not less than `n`.

### R1 — `pool_init`

- **R1.1** The **effective block size** is
  `round_up(max(block_size, sizeof(void *)), POOL_ALIGN)`. `pool_block_size()` returns it.
- **R1.2** Block 0 starts at the first address inside the buffer that is a multiple of
  `POOL_ALIGN`. Bytes skipped to reach it are not used.
- **R1.3** The capacity is the number of whole blocks that fit between block 0 and the end of
  the buffer. The pool never reads or writes a byte outside the buffer.
- **R1.4** `pool_init` returns `POOL_ERR_ARG`, and writes nothing to the buffer, when `pool`
  or `buffer` is `NULL`, when `block_size` is 0, when computing the effective block size
  would overflow `size_t`, or when not even one block fits.
- **R1.5** On success it returns `POOL_OK`; all blocks are free; `pool_free_count()` and
  `pool_min_free()` both equal `pool_capacity()`.
- **R1.6** Calling `pool_init` again on the same `pool_t` discards the old state completely.

### R2 — `pool_alloc`

- **R2.1** Returns a free block, or `NULL` if there is none or `pool` is `NULL`.
- **R2.2** Constant time: no loop, no recursion, no call whose cost depends on the pool's
  state.
- **R2.3** A freshly initialised pool hands out its blocks in ascending address order,
  starting with block 0.
- **R2.4** An exhausted pool stays valid: further calls return `NULL`, and it works normally
  again as soon as a block is freed.

### R3 — the blocks

- **R3.1** Every byte of the effective block size belongs to the caller while the block is
  allocated. The pool keeps no bookkeeping inside allocated blocks.
- **R3.2** Blocks do not overlap, and every block starts at a multiple of `POOL_ALIGN`.

### R4 — `pool_free`

- **R4.1** The checks are made in this order, and the first that applies decides the result:

  | Condition | Result |
  |---|---|
  | `pool` or `block` is `NULL` | `POOL_ERR_ARG` |
  | `block` is not inside the pool's block area (below block 0, or at or beyond the end of the last block) | `POOL_ERR_RANGE` |
  | `block` is inside the block area but is not the start of a block | `POOL_ERR_ALIGN` |
  | the block is already free (freed before, or never allocated) | `POOL_ERR_DOUBLE_FREE` |
  | otherwise | `POOL_OK` |

- **R4.2** On any error the pool is unchanged.
- **R4.3** On success the block becomes the **next** one `pool_alloc` returns (last freed,
  first reused).
- **R4.4** The range check must be valid C for *any* pointer value, including the address of
  an unrelated object.

### R5 — accounting

- **R5.1** `pool_free_count()` is the number of free blocks at that moment.
- **R5.2** `pool_min_free()` is the smallest value the free count has had since the last
  `pool_init`. Freeing never raises it.
- **R5.3** All four accessors return 0 for a `NULL` pool.

### Constraints on the implementation

- **C1** No `malloc`, `calloc`, `realloc` or `free`. The Makefile inspects your object file.
- **C2** No memory other than the caller's buffer and the `pool_t`. No global or `static`
  variables.
- **C3** Zero warnings under `-std=c11 -Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion
  -Wstrict-prototypes` with gcc and clang.
- **C4** No undefined behaviour: `make SAN=1 test` passes.

## Tasks

1. Implement `pool_init` and the four accessors until the five `r1_*` tests pass.
2. Implement `pool_alloc` (`r2_*`, `r3_*`).
3. Implement `pool_free` (`r4_*`), then the low-water mark (`r5_*`).
4. Get `stress_matches_a_shadow_model` to pass. It performs 50,000 pseudo-random operations
   and compares every result with an independent model of which blocks are out.
5. Run the sanitizer build and the second compiler.
6. Write a file `lab/NOTES.md` (it is yours; nothing checks it) answering:
   - **Q1.** What is the worst-case cost of your `pool_free`, in terms of the pool's state?
     Which requirement forces that cost, and what would you have to give up, or add, to make
     it constant?
   - **Q2.** Requirement R1.1 takes the maximum with `sizeof(void *)`. On your machine, is
     there any `block_size` for which that makes a difference? Find a value of `POOL_ALIGN`
     for which it would.
   - **Q3.** A 500-byte buffer starts at an address ending in `0x8` and the requested block
     size is 24. Compute the effective block size, the address offset of block 0, the
     capacity and the number of buffer bytes that are never used, for `POOL_ALIGN` = 16 and
     for `POOL_ALIGN` = 8.
   - **Q4.** Your pool is to be shared by an interrupt handler (which allocates) and a task
     (which frees). Name the exact statements in your code that must not be interrupted, and
     say what could happen to the free list if they were.
   - **Q5.** The caller frees a block and then keeps writing to its first 8 bytes. What
     happens to your pool, when is the damage noticed, and which of your checks, if any,
     reports it?

## Self-check

```sh
make test                         # ends: 16 tests, ... 0 failed checks, 0 failed tests
make clean && make test CC=clang
make clean && make test SAN=1
```

Acceptance criteria:

- all three commands exit with status 0;
- each prints `ok: pool.o does not reference malloc/calloc/realloc/free`;
- `pool_alloc` contains no loop (check it by reading; the tests cannot);
- `NOTES.md` answers Q1–Q5, with numbers where the question asks for them.

Compare with `solutions/lab/` only after that. The reference passes the same tests from its
own directory with `make test`.

## Troubleshooting

- **`utest.h: No such file or directory`.** You are building outside the repository tree or
  moved the lab directory. Pass the path explicitly:
  `make test UTEST=/path/to/reusable-libraries/c/test-framework`.
- **`Floating point exception` (or a crash with no test output).** On x86 this is how an
  integer division by zero is reported. Look at every division and `%` in your code and ask
  what the divisor is when the arguments are unusual, in particular after an arithmetic
  overflow.
- **`r1_init_rejects_unusable_arguments` fails only for `SIZE_MAX`.** Rounding a number up
  adds to it first. Decide whether that addition can wrap before you perform it.
- **`r1_unaligned_buffer_is_aligned_and_capacity_shrinks` fails.** Work out on paper, for a
  buffer address ending in `0x1`, `0x8` and `0x0`, how many bytes must be skipped. The third
  case is the one that goes wrong.
- **`r3_blocks_are_fully_writable_and_do_not_overlap` fails after the blocks are freed.** The
  test overwrites every byte of every allocated block. If your pool stored anything in an
  allocated block and relied on it later, that information is gone.
- **`r4_free_rejects_null_and_foreign_pointers` gets `POOL_ERR_ALIGN` or
  `POOL_ERR_DOUBLE_FREE` instead of `POOL_ERR_RANGE`.** The order of the checks in R4.1
  matters. Also check the upper bound: the address one past the last block is outside.
- **`r4_double_free_is_rejected_and_harmless` passes its first check and fails a later one.**
  Comparing with the most recently freed block only is not enough: the test frees another
  block in between.
- **`-Wconversion` errors.** Each marks a place where a value is narrowed or changes
  signedness. Convince yourself the conversion is correct before silencing it, and prefer
  integer types of the right width (`size_t`, `uintptr_t`) over casts.
- **A test passes normally and fails with `SAN=1`.** Read the sanitizer report first: it
  names the line that read or wrote out of bounds, exactly as in section 5 of the chapter.
- **`FAIL: the pool must not use the C heap`.** The lines above the message are the heap
  symbols your object file refers to.

## Extensions

1. **Constant-time double-free detection.** Meet R4.1 with a `pool_free` whose cost does not
   depend on the number of free blocks. You will need extra state: decide where it lives
   (the caller must supply the memory), how many bits per block it costs, and how `pool_init`
   reports that the caller did not supply enough.
2. **Interrupt-safe variant.** Add a pair of hooks, `POOL_LOCK()` and `POOL_UNLOCK()`, that
   default to nothing and that a port can define as "disable interrupts and remember the
   previous state" / "restore it". Place them so that the protected region is as short as
   possible, and explain why a mutex is not an acceptable definition of these hooks for a
   pool used from an interrupt handler.
3. **Poisoning.** In a debug build, fill a block with one pattern when it is freed and check
   the pattern (apart from the link) when it is allocated again. Which bug class does this
   detect, how late, and what does it cost?
4. **Typed wrapper.** Write a macro that declares a pool for one struct type, with a
   correctly sized and aligned static buffer and `alloc`/`free` functions that take and
   return that type instead of `void *`.
5. **Size classes.** Build a small allocator from three of your pools (for example 32, 64 and
   256 bytes) with `alloc(size)` choosing the smallest class that fits. How does `free(ptr)`
   find the right pool without being told the size? Measure the internal fragmentation for a
   request distribution of your choice.
6. **Port it.** Build your `pool.c` for a Cortex-M with `arm-none-eabi-gcc` and look at the
   disassembly of `pool_alloc` (`arm-none-eabi-objdump -d`). Count the instructions on the
   success path. Is there a loop or a call?

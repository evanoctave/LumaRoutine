---
id: kb-procedure-find-memory-leak
title: "Procedure: find a memory leak"
type: procedure
domain: debugging
tags: [procedure, memory, leak, heap]
difficulty: 2
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [leak hunting]
sources: [tb-1-04-dynamic-memory-management, tb-3-09-debugging-tools-and-methodology]
---

# Procedure: find a memory leak

## When to use
Resident memory or heap use grows without bound, or an embedded system fails allocations after hours. A leak is allocated memory the program will never free.

## What you need
Source with debug information (`-g`), a repeatable workload, AddressSanitizer (ASan) or Valgrind on Linux, `leaks` on macOS.

## Decision path
```mermaid
flowchart TD
  A["Memory grows"] --> B{"Grows per operation?"}
  B -->|no, plateaus| C["Cache or allocator retention"]
  B -->|yes| D{"Runs on a host?"}
  D -->|yes| E["ASan or Valgrind"]
  D -->|no| F["Track heap free on target"]
  E --> G{"Leak reported?"}
  G -->|no| H["Still reachable: growing container"]
  G -->|yes| I["Fix owner, add test"]
```

## Steps
1. **Confirm growth.** Run the same operation 10, 100 and 1000 times and record memory: `ps -o rss= -p <pid>`. Healthy: flat after warm-up. Linear growth with the count indicates a leak.
2. **Also check non-heap resources**: `ls /proc/<pid>/fd | wc -l` for descriptors, thread count, `mmap` regions.
3. **Sanitizer run** (Linux):

```sh
gcc -std=c11 -g -fno-omit-frame-pointer -fsanitize=address main.c -o app
ASAN_OPTIONS=detect_leaks=1 ./app
```

Healthy: exit with no report. A report gives the allocation stack of each leaked block. Fix "direct" leaks first; "indirect" ones are usually owned by them.
4. **Or Valgrind** (build without sanitizers): `valgrind --leak-check=full --show-leak-kinds=all ./app`. "Definitely lost" is a leak; "still reachable" at exit may be a list that grows forever. macOS: `leaks --atExit -- ./app`.
5. **Exit cleanly.** Leak checkers report at exit; a daemon needs a signal handler that returns from `main`.
6. **Reduce** to a small test that runs one code path repeatedly ([[minimal-reproducible-examples]]). Error paths are the common source: every early `return` after `malloc`.
7. **On a microcontroller**, log free heap and its minimum: FreeRTOS `xPortGetFreeHeapSize()` and `xPortGetMinimumEverFreeHeapSize()` (heap_4 and heap_5 provide the latter). Or wrap allocate and free with a live-block counter and a caller tag. Healthy: returns to the same value after each cycle.
8. **Fix the ownership**, not the symptom: state who frees each pointer, use one cleanup exit path in C, RAII (resource acquisition is initialization) in C++.
9. **Rerun** step 1 and keep the loop as a regression test with an allocation count.

## Common dead ends
- Restarting the process on a timer.
- Reading resident set size only: `free` often does not return pages to the operating system, so a plateau is not a leak.
- Fragmentation: total free is large but no block is big enough ([[memory-management-in-rtos]]).

## Pitfalls
- `p = realloc(p, n)` loses the block when it fails.
- Two owners "fixing" a leak by both freeing: now a double free.
- `std::shared_ptr` cycles; break one edge with `std::weak_ptr`.

## Related
[[malloc-free-rules]], [[valgrind-memcheck]], [[address-sanitizer-output]], [[sanitizers]], [[raii]], [[smart-pointers]], [[memory-pools]]

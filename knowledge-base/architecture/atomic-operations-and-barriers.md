---
id: kb-atomic-operations-and-barriers
title: Atomic Operations and Memory Barriers
type: note
domain: architecture
tags: [atomics, barriers, concurrency]
difficulty: 4
status: draft
prerequisites: [kb-volatile-keyword, kb-race-conditions]
next: [kb-lock-free-spsc-queue]
verified: false
updated: 2026-12-23
aliases: [atomics, DMB, DSB, ISB, LDREX STREX]
sources: [tb-4-05-interrupts-and-exceptions, tb-2-07-concurrency-and-multithreading]
---

# Atomic Operations and Memory Barriers

An atomic operation is seen by other threads and interrupts as either not started or complete. A barrier restricts the reordering of memory accesses by compiler and processor. `volatile` gives neither.

C11 `<stdatomic.h>` handles both:

| Order | Guarantee |
|---|---|
| `memory_order_relaxed` | atomic only |
| `memory_order_release` (store) | earlier writes are visible to a thread that acquires this value |
| `memory_order_acquire` (load) | later accesses stay after it |
| `memory_order_seq_cst` (default) | plus one total order of all such operations |

```c
#include <stdatomic.h>
#include <stdbool.h>

static int payload;
static atomic_bool ready;

void publish(int v)           /* one producer */
{
    payload = v;
    atomic_store_explicit(&ready, true, memory_order_release);
}

bool consume(int *out)        /* one consumer */
{
    if (!atomic_load_explicit(&ready, memory_order_acquire))
        return false;
    *out = payload;
    return true;
}

unsigned count(atomic_uint *c) { return atomic_fetch_add(c, 1u); }
```

Cortex-M3/M4 implement read-modify-write with `LDREX`/`STREX`: the store fails if the exclusive monitor was cleared (as happens on exception entry and return), and the code retries. Cortex-M0/M0+ lack these instructions, so firmware masks interrupts briefly.

| Instruction | Use |
|---|---|
| `DMB` (data memory barrier) | order memory accesses before and after |
| `DSB` (data synchronization barrier) | wait until prior accesses complete, e.g. before `WFI` |
| `ISB` (instruction synchronization barrier) | refetch, e.g. after writing `CONTROL` or enabling the FPU |

## Pitfalls

- `volatile int n; n++;` shared with an interrupt handler: it is a load, add, store, and updates are lost.
- Clearing a peripheral flag at the very end of a handler and re-entering because the write is still buffered; read it back or use `DSB`.
- Assuming 64-bit atomics are lock-free on a 32-bit core; a lock-based library fallback can deadlock in a handler.
- Code that works on x86 (strong ordering) failing on Arm (weak ordering).

## Related

[[volatile-keyword]] · [[critical-sections]] · [[race-conditions]] · [[cpp-atomics-and-memory-order]] · [[lock-free-spsc-queue]] · [[interrupt-safe-apis]]

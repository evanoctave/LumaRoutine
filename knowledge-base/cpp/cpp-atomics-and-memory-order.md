---
id: kb-cpp-atomics-and-memory-order
title: "C++ atomics and memory order"
type: note
domain: cpp
tags: [cpp, concurrency, atomics]
difficulty: 4
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [std::atomic, acquire, release, memory_order]
sources: [tb-2-07-concurrency-and-multithreading]
---

# C++ atomics and memory order

`std::atomic<T>` provides indivisible reads, writes and read-modify-writes that are not data races, plus ordering guarantees for the surrounding memory accesses. A data race on a non-atomic object (two threads, at least one writing, no synchronization) is undefined behavior.

| `std::memory_order_` | Guarantee |
|---|---|
| `relaxed` | atomicity only; no ordering of other data |
| `acquire` (load) | later accesses cannot move before it |
| `release` (store) | earlier accesses cannot move after it |
| `acq_rel` | both, for read-modify-write |
| `seq_cst` (default) | acquire/release plus one total order of all `seq_cst` operations |

A release store **synchronizes with** an acquire load that reads that value: everything written before the store is then visible after the load.

```cpp
#include <atomic>

int payload;                          // ordinary data
std::atomic<bool> ready{false};
std::atomic<unsigned> hits{0};

void producer() {
    payload = 42;
    ready.store(true, std::memory_order_release);
}
bool consumer(int& out) {
    if (!ready.load(std::memory_order_acquire)) return false;
    out = payload;                    // guaranteed to see 42
    return true;
}
void count() { hits.fetch_add(1, std::memory_order_relaxed); }
```

On Cortex-M, check `std::atomic<T>::is_always_lock_free`. Cortex-M3/M4 have exclusive load/store instructions for up to 32 bits; Cortex-M0/M0+ (ARMv6-M) do not, and 64-bit atomics are not lock-free on these cores, so calls into a support library may appear. A lock-based atomic shared with an interrupt can deadlock.

## Pitfalls

- `volatile` is neither atomic nor a thread ordering primitive.
- `x = x + 1;` on an atomic is two atomic operations, not one; use `++x` or `fetch_add`.
- A `relaxed` flag guarding other data: works on x86 by luck, fails on weaker hardware or after compiler reordering.
- `compare_exchange_weak` may fail spuriously; call it in a loop. It overwrites `expected` on failure.
- Several atomics updated together are not one transaction; use a mutex.

## Related

- [[atomic-operations-and-barriers]]
- [[volatile-keyword]]
- [[race-conditions]]
- [[lock-free-spsc-queue]]
- [[critical-sections]]
- [[thread-sanitizer-output]]

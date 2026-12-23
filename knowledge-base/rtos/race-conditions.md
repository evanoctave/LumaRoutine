---
id: kb-race-conditions
title: "Race conditions"
type: note
domain: rtos
tags: [rtos, concurrency]
difficulty: 2
status: draft
prerequisites: [kb-tasks-and-threads]
next: [kb-mutex-vs-semaphore, kb-reentrancy]
verified: false
updated: 2026-12-23
aliases: ["data race"]
sources: [tb-2-07-concurrency-and-multithreading, tb-4-17-rtos-fundamentals-and-freertos]
---

# Race conditions

A race condition is a result that depends on the timing of concurrent activities. A **data race** is narrower and defined by the C and C++ standards: two threads access the same object, at least one writes, the accesses are not both atomic, and nothing orders them. A data race is undefined behaviour. Code with no data race can still have a race condition (check, unlock, then act).

`count++` is a load, an add and a store:

```text
count = 5
task:  load 5            add 1            store 6
ISR:            load 5, add 1, store 6
result: 6, expected 7 (one update lost)
```

| Fix | Use when |
|---|---|
| Single owner plus queue | structure allows it; simplest to reason about |
| Mutex | threads or tasks only |
| Critical section (mask interrupts) | data shared with an interrupt service routine (ISR); keep it tiny |
| Atomic (`<stdatomic.h>`, `std::atomic`) | one variable, read-modify-write |
| Lock-free single-producer single-consumer queue | exactly one of each |

```c
#include <stdatomic.h>

static atomic_uint events;

void on_event(void)        { atomic_fetch_add(&events, 1u); }
unsigned take_events(void) { return atomic_exchange(&events, 0u); }
```

Finding them: build host code with `-fsanitize=thread`, stress it, and check an invariant. A clean run does not prove absence; the tool only sees code that executed.

## Pitfalls

- `volatile` as a fix. It forces accesses to happen but gives neither atomicity nor inter-thread ordering.
- "A 32-bit write is atomic on Cortex-M, so it is safe." An aligned word store does not tear, but a read-modify-write or a multi-word structure still races.
- Protecting each field separately when the invariant spans several.
- Read-modify-write of a GPIO output register from two contexts; on STM32 use the BSRR set/reset register.
- A bug that vanishes when logging is added: timing changed, not fixed.

## Related

- [[atomic-operations-and-barriers]]
- [[cpp-atomics-and-memory-order]]
- [[volatile-keyword]]
- [[critical-sections]]
- [[reentrancy]]
- [[procedure-find-data-race]]
- [[thread-sanitizer-output]]
- [[lock-free-spsc-queue]]

Chapter: `tb-2-07-concurrency-and-multithreading`.

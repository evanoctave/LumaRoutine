---
id: kb-procedure-find-data-race
title: "Procedure: find a data race"
type: procedure
domain: debugging
tags: [procedure, concurrency, race, threads]
difficulty: 4
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [race hunting]
sources: [tb-2-07-concurrency-and-multithreading, tb-4-17-rtos-fundamentals-and-freertos]
---

# Procedure: find a data race

## When to use
Results differ between runs, counters come up short, or a crash appears only under load or optimisation. A data race is two threads (or a thread and an interrupt) accessing the same object without ordering, at least one writing.

## What you need
ThreadSanitizer (TSan) capable gcc or clang for host code, a stress loop with an invariant, the list of every shared object.

## Decision path
```mermaid
flowchart TD
  A["Intermittent wrong result"] --> B{"Reproducible on host?"}
  B -->|yes| C["TSan plus stress loop"]
  B -->|no| D["Audit shared data on target"]
  C --> E{"Report?"}
  E -->|yes| F["Add synchronisation"]
  E -->|no| G["Check invariants, logic races"]
  D --> F
  F --> H["Repeat stress many times"]
```

## Steps
1. **Write the invariant** (items produced equals items consumed) and assert it. Healthy: holds in every run.
2. **Stress** it: many iterations, more threads than cores, run in a loop (`for i in $(seq 200); do ./app || break; done`).
3. **Build with TSan** (not together with AddressSanitizer):

```sh
gcc -std=c11 -g -O1 -fsanitize=thread race.c -pthread -o race && ./race
```

Healthy: no warnings. A report shows two access stacks and where each thread was created. If TSan aborts with an "unexpected memory mapping" message, try `setarch $(uname -m) -R ./race`. `valgrind --tool=helgrind` is an alternative on Linux.
4. **For each report**, name the object and the rule that should protect it: one mutex per invariant, atomics for single independent values, or single ownership with message passing ([[queues-and-message-passing]]).
5. **On a microcontroller**, list every variable touched by both an interrupt service routine (ISR) and main code or two tasks. For each read-modify-write or multi-word value, require a [[critical-sections|critical section]], a lock-free single-producer single-consumer design, or an RTOS primitive. `volatile` alone does not make it atomic.
6. **Make it deterministic** to confirm the theory: insert a delay or yield between the read and the write, or pend the interrupt from the debugger inside the window. Healthy: the failure now happens on demand before the fix and never after.
7. **Check lock order** if you added locks ([[deadlock]]).
8. **Rerun** TSan and the stress loop.

## What TSan cannot see
- Code paths that did not execute.
- Race conditions that are not data races: each access is locked but the check and the act are separate.
- Hardware such as DMA writing a buffer.

## Common dead ends
- Sprinkling `sleep` until it passes.
- Logging inside the window, which serialises the threads and hides the bug ([[heisenbugs]]).
- Concluding "no race" from a passing run.

## Pitfalls
- Protecting writes but not reads.
- Returning a pointer to protected data and using it after unlock.
- Relaxed atomics used as a ready flag; publish with release, consume with acquire.

## Related
[[race-conditions]], [[thread-sanitizer-output]], [[mutex-vs-semaphore]], [[cpp-atomics-and-memory-order]], [[atomic-operations-and-barriers]], [[lock-free-spsc-queue]], [[interrupt-safe-apis]]

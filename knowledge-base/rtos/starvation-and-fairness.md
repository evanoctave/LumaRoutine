---
id: kb-starvation-and-fairness
title: "Starvation and fairness"
type: note
domain: rtos
tags: [rtos, scheduling, concurrency]
difficulty: 2
status: draft
prerequisites: [kb-scheduling-algorithms]
next: [kb-deadlock]
verified: false
updated: 2026-12-23
aliases: ["starvation", "livelock"]
sources: [tb-6-03-scheduling, tb-2-07-concurrency-and-multithreading, tb-4-17-rtos-fundamentals-and-freertos]
---

# Starvation and fairness

Starvation is a ready or waiting thread that is postponed indefinitely while the system as a whole keeps working. Fairness is a guarantee that each contender gets service within some bound. In a deadlock nobody in the cycle can ever run; a starved thread could run but is never chosen.

| Cause | Example | Remedy |
|---|---|---|
| Strict priority | a high task polls in a loop, low tasks never run | block on an event instead |
| Lock barging | a task releases and immediately retakes a lock; an equal-priority waiter is not yet running | hold less, yield, or queue requests to an owner task |
| Reader preference | a steady stream of readers keeps the writer out | writer-preferring or phase-fair lock |
| Livelock | two threads keep backing off and retrying together | randomized back-off, lock ordering |

A CPU share check for fixed priorities: a low task makes progress only if the higher-priority tasks together have utilization $\sum C_j / T_j < 1$.

Remedies differ by system. General-purpose schedulers (the default Linux policy) share time among all runnable threads. A fixed-priority RTOS deliberately does not: starvation of low priorities under overload is the designed behaviour, so the design must leave slack. Aging (raising the priority of long-waiting work) is possible but makes timing analysis harder.

The FreeRTOS idle task runs at priority 0. If it never runs, memory of self-deleted tasks is not reclaimed, and low-power sleep in the idle path never happens. A watchdog kicked only from a low-priority task, or a check-in scheme where each task reports progress, detects starvation.

## Pitfalls

- Using `taskYIELD()` to let lower priorities run: it yields only to ready tasks of equal or higher priority.
- Kicking the watchdog from a timer interrupt, which keeps running while every task starves.
- Assuming waiters are served in arrival order. FreeRTOS wakes the highest-priority waiter first.
- Testing only under light load.

## Related

- [[scheduling-algorithms]]
- [[deadlock]]
- [[priority-inversion]]
- [[watchdog-timers]]
- [[rate-monotonic-scheduling]]
- [[linux-scheduling]]

Chapters: `tb-6-03-scheduling`, `tb-4-17-rtos-fundamentals-and-freertos`.

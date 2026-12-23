---
id: kb-priority-inversion
title: "Priority inversion"
type: note
domain: rtos
tags: [rtos, synchronization, scheduling]
difficulty: 3
status: draft
prerequisites: [kb-mutex-vs-semaphore, kb-scheduling-algorithms]
next: [kb-deadlock]
verified: false
updated: 2026-12-23
aliases: ["priority inheritance", "priority ceiling"]
sources: [tb-4-17-rtos-fundamentals-and-freertos, tb-2-07-concurrency-and-multithreading]
---

# Priority inversion

Priority inversion is a high-priority task waiting on a lower-priority one. Waiting for the holder of a lock is unavoidable and short if critical sections are short. It becomes **unbounded** when a medium-priority task, which does not use the lock, preempts the holder and so delays the high task for as long as it likes.

```text
H          blocks on lock ................................ runs
M                    ran------ long computation ------done
L  lock....          (preempted by M, still holds lock)  unlock
```

| Remedy | Mechanism | Note |
|---|---|---|
| Priority inheritance | holder temporarily gets the priority of the highest waiter | FreeRTOS mutexes do this; semaphores do not |
| Priority ceiling | holder runs at the lock's preset ceiling (highest priority of any user) while holding it | POSIX `PTHREAD_PRIO_PROTECT`; also prevents lock-order deadlock on one core if holders never block |
| Avoid sharing | one gatekeeper task owns the resource and takes requests from a queue | removes the lock |
| Short critical section | mask interrupts around a few instructions | holder cannot be preempted by tasks |

On a POSIX system inheritance is opt-in, through `pthread_mutexattr_setprotocol` with `PTHREAD_PRIO_INHERIT`.

The 1997 Mars Pathfinder resets are the well-known field case: a priority inversion on a VxWorks mutex, fixed by enabling priority inheritance.

## Pitfalls

- Using a binary semaphore as a lock. It has no owner, so the kernel cannot boost anyone.
- Treating inheritance as a cure. It bounds the delay; it does not remove it, and chains of nested locks add up.
- Assuming FreeRTOS restores the base priority as soon as the contested mutex is released. With several mutexes held, its simplified implementation may keep the raised priority until all are given back.
- Blocking, delaying or printing while holding a lock that a high-priority task needs.

## Related

- [[mutex-vs-semaphore]]
- [[scheduling-algorithms]]
- [[critical-sections]]
- [[queues-and-message-passing]]
- [[rate-monotonic-scheduling]]
- [[deadlock]]

Chapters: `tb-4-17-rtos-fundamentals-and-freertos`, `tb-2-07-concurrency-and-multithreading`.

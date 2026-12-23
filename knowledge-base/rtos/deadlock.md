---
id: kb-deadlock
title: "Deadlock"
type: note
domain: rtos
tags: [rtos, concurrency, synchronization]
difficulty: 3
status: draft
prerequisites: [kb-mutex-vs-semaphore]
next: [kb-starvation-and-fairness]
verified: false
updated: 2026-12-23
aliases: ["deadly embrace", "lock ordering"]
sources: [tb-2-07-concurrency-and-multithreading, tb-4-17-rtos-fundamentals-and-freertos]
---

# Deadlock

Deadlock is a set of threads each waiting for something only another member of the set can provide, so none ever proceeds.

```text
task A: lock(m1) ... lock(m2)   waits for B
task B: lock(m2) ... lock(m1)   waits for A
```

All four Coffman conditions must hold; break any one:

| Condition | Meaning | Way to break it |
|---|---|---|
| Mutual exclusion | resource cannot be shared | give it one owner task, use message passing |
| Hold and wait | hold one while requesting another | take everything at once, or release before asking |
| No preemption | cannot be forced away | try-lock or timeout, then release and retry |
| Circular wait | cycle of waiters | global lock order |

The practical rule is a documented **lock order**: every code path acquires locks in the same order. Order by a fixed rank, or for two objects of the same kind, by address or ID.

```c
#include <pthread.h>
#include <stdint.h>

void lock_pair(pthread_mutex_t *a, pthread_mutex_t *b) /* a != b */
{
    if ((uintptr_t)a > (uintptr_t)b) {
        pthread_mutex_t *t = a;
        a = b;
        b = t;
    }
    pthread_mutex_lock(a);
    pthread_mutex_lock(b);
}
```

In C++, `std::scoped_lock` acquires several mutexes without deadlocking.

Diagnosis: halt and inspect every thread's backtrace (`thread apply all bt` in GDB). On an RTOS, a thread-aware debugger or the task list shows what each task is blocked on.

## Pitfalls

- Calling a callback while holding a lock: it may take another lock and invert the order.
- Self-deadlock on a non-recursive mutex.
- Waiting forever (`portMAX_DELAY`) with no timeout, report or watchdog.
- Retrying after timeout without releasing what you hold, or retrying in lockstep, which gives livelock.
- Deadlock without mutexes: full queues, `join` cycles, or signalling a condition nobody rechecks.

## Related

- [[mutex-vs-semaphore]]
- [[starvation-and-fairness]]
- [[priority-inversion]]
- [[thread-sanitizer-output]]
- [[watchdog-timers]]
- [[queues-and-message-passing]]

Chapters: `tb-2-07-concurrency-and-multithreading`, `tb-4-17-rtos-fundamentals-and-freertos`.

---
id: kb-mutex-vs-semaphore
title: "Mutex vs semaphore"
type: note
domain: rtos
tags: [rtos, synchronization]
difficulty: 2
status: draft
prerequisites: [kb-race-conditions]
next: [kb-priority-inversion, kb-deadlock]
verified: false
updated: 2026-12-23
aliases: ["semaphore", "mutex", "binary semaphore"]
sources: [tb-4-17-rtos-fundamentals-and-freertos, tb-2-07-concurrency-and-multithreading]
---

# Mutex vs semaphore

A mutex (mutual exclusion lock) is owned: the thread that locks it must unlock it, and it protects data. A semaphore is a counter with no owner: `give` increments it, `take` waits until it is non-zero and decrements it. It signals events or counts identical resources.

| | Mutex | Binary semaphore | Counting semaphore |
|---|---|---|---|
| Purpose | exclusive access | "it happened" signal | N events or N free items |
| Owner | yes | no | no |
| Priority inheritance (FreeRTOS) | yes | no | no |
| Given from an interrupt service routine (ISR) | never | yes | yes |

```c
#include "FreeRTOS.h"
#include "semphr.h"

static SemaphoreHandle_t lock;   /* created elsewhere: xSemaphoreCreateMutex() */
static unsigned shared_count;

int count_add(void)
{
    if (xSemaphoreTake(lock, pdMS_TO_TICKS(10)) != pdTRUE) {
        return -1;               /* timed out: do NOT touch the data */
    }
    shared_count++;
    xSemaphoreGive(lock);
    return 0;
}
```

A recursive mutex may be taken repeatedly by its owner and must be given the same number of times; in FreeRTOS it has its own take and give calls.

## Pitfalls

- A binary semaphore used as a lock: no inheritance, and any task can "unlock" it.
- A binary semaphore used to count: two gives before a take leave one token, and an event is lost. Use a counting semaphore or a queue.
- Ignoring a failed take and entering the section anyway.
- Taking a non-recursive mutex twice in one task: it blocks on itself.
- Trying to lock a mutex in an ISR. An ISR cannot block or own it; defer the work to a task.
- Protecting the writes but not the reads of a multi-word value.

## Related

- [[priority-inversion]]
- [[deadlock]]
- [[race-conditions]]
- [[task-notifications-and-events]]
- [[critical-sections]]
- [[snippet-pthread-mutex-condvar]]
- [[kernel-synchronization]]

Chapters: `tb-4-17-rtos-fundamentals-and-freertos`, `tb-2-07-concurrency-and-multithreading`.

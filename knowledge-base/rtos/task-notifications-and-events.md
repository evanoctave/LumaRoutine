---
id: kb-task-notifications-and-events
title: "Task notifications and event groups"
type: note
domain: rtos
tags: [rtos, freertos, synchronization]
difficulty: 3
status: draft
prerequisites: [kb-freertos-essentials, kb-mutex-vs-semaphore]
next: [kb-software-timers]
verified: false
updated: 2026-12-23
aliases: ["direct-to-task notification", "event flags"]
sources: [tb-4-17-rtos-fundamentals-and-freertos]
---

# Task notifications and event groups

A direct-to-task notification is a 32-bit value plus a pending state stored inside a FreeRTOS task's control block; signalling it needs no separate kernel object. An event group is a shared set of flag bits that tasks can wait on in combinations.

| | Notification | Event group | Queue or semaphore |
|---|---|---|---|
| Who can wait | only the notified task | any number of tasks | any number |
| Wait for "any/all of these bits" | bits arrive one notify at a time; you loop | yes | no |
| Data | one 32-bit value | 24 bits with 32-bit ticks, 8 with 16-bit ticks | copied items |
| Cost | lowest RAM and time | object | object |

```c
#include <stdint.h>
#include "FreeRTOS.h"
#include "task.h"

#define EVT_RX  (1u << 0)
#define EVT_ERR (1u << 1)

void io_task(void *arg)
{
    (void)arg;
    for (;;) {
        uint32_t bits = 0;
        xTaskNotifyWait(0, 0xFFFFFFFFu, &bits, portMAX_DELAY); /* clear on exit */
        if (bits & EVT_RX)  { /* drain all received data */ }
        if (bits & EVT_ERR) { /* handle the error */ }
    }
}
```

Senders use `xTaskNotify(handle, EVT_RX, eSetBits)` or the `FromISR` form. `xTaskNotifyGive` with `ulTaskNotifyTake` acts as a lightweight binary or counting semaphore.

## Pitfalls

- Treating bits as counts: two receptions before the task runs set one bit. Drain the source completely.
- Using one task's notification index for two unrelated purposes; a library call may use notifications too (stream buffers do).
- Expecting a sender to block when the receiver is busy: it cannot.
- `xEventGroupSetBitsFromISR` is deferred to the timer service task, so it can fail if the timer command queue is full, and its latency depends on that task's priority.

## Related

- [[freertos-essentials]]
- [[mutex-vs-semaphore]]
- [[queues-and-message-passing]]
- [[software-timers]]
- [[interrupt-safe-apis]]
- [[event-driven-firmware]]

Chapter: `tb-4-17-rtos-fundamentals-and-freertos`.

---
id: kb-software-timers
title: "Software timers"
type: note
domain: rtos
tags: [rtos, freertos, timing]
difficulty: 2
status: draft
prerequisites: [kb-rtos-tick-and-tickless]
next: []
verified: false
updated: 2026-12-23
aliases: ["timer service task", "timer daemon"]
sources: [tb-4-17-rtos-fundamentals-and-freertos]
---

# Software timers

A software timer is a kernel object that calls a function after a number of ticks, once (one-shot) or repeatedly (auto-reload). In FreeRTOS all callbacks run in one **timer service task**, not in an interrupt; `xTimerStart` and similar calls send commands to it through a queue.

| | Software timer | Task with delay | Hardware timer |
|---|---|---|---|
| Resolution | one tick | one tick | timer clock |
| RAM | small, shared stack | own stack | none, but a peripheral |
| May block | no | yes | no (ISR) |

```c
#include "FreeRTOS.h"
#include "timers.h"

static void on_timeout(TimerHandle_t t)
{
    (void)t;           /* short and non-blocking */
}

TimerHandle_t make_timeout(void)
{
    /* pdFALSE = one-shot; (re)start it with xTimerReset */
    return xTimerCreate("tmo", pdMS_TO_TICKS(100), pdFALSE, NULL, on_timeout);
}
```

Settings: `configUSE_TIMERS`, `configTIMER_TASK_PRIORITY`, `configTIMER_QUEUE_LENGTH`, `configTIMER_TASK_STACK_DEPTH`.

A common use is a communication timeout: reset the timer on each received byte; if the callback runs, the line went quiet.

## Pitfalls

- Blocking in a callback (delay, long take) stalls every other timer and can deadlock the service task.
- A low timer-task priority delays callbacks behind application tasks.
- A full command queue makes start or stop fail; check the return value. Calls from a callback must use a zero wait.
- Assuming `xTimerStop` has taken effect when it returns: the command may not yet be processed, so the callback can still run. Make it tolerate that.
- A stack too small for what the callbacks call.

## Related

- [[rtos-tick-and-tickless]]
- [[timers-and-counters]]
- [[watchdog-timers]]
- [[task-notifications-and-events]]
- [[callback-patterns-in-c]]
- [[freertos-essentials]]

Chapter: `tb-4-17-rtos-fundamentals-and-freertos`.

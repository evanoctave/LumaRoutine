---
id: kb-rtos-tick-and-tickless
title: "RTOS tick and tickless idle"
type: note
domain: rtos
tags: [rtos, timing, low-power]
difficulty: 3
status: draft
prerequisites: [kb-scheduling-algorithms, kb-timers-and-counters]
next: [kb-software-timers]
verified: false
updated: 2026-12-23
aliases: ["SysTick", "tickless idle"]
sources: [tb-4-17-rtos-fundamentals-and-freertos]
---

# RTOS tick and tickless idle

The tick is a periodic timer interrupt (SysTick in the standard Cortex-M ports) that advances the kernel's time count, wakes tasks whose delays expired and time-slices equal priorities. Tickless idle stops that periodic interrupt while every task is blocked, so the CPU can sleep longer.

| Quantity | Value at `configTICK_RATE_HZ` = 1000 |
|---|---|
| Tick period | 1 ms |
| `vTaskDelay(1)` | ends at the next tick: anywhere from just above 0 to 1 ms |
| 32-bit tick count wraps after | $2^{32}$ ms, about 49.7 days |

`vTaskDelay(n)` is relative to the call, so a periodic loop drifts by its execution time. `vTaskDelayUntil` (or `xTaskDelayUntil`) is relative to the previous wake time:

```c
#include "FreeRTOS.h"
#include "task.h"

void periodic_task(void *arg)
{
    (void)arg;
    TickType_t last = xTaskGetTickCount();
    for (;;) {
        vTaskDelayUntil(&last, pdMS_TO_TICKS(10));
        /* 10 ms job */
    }
}
```

Elapsed-time tests stay correct across wrap when written as an unsigned subtraction, `(now - start) >= timeout`.

With `configUSE_TICKLESS_IDLE`, the idle task computes how long nothing needs to run, programs a wake-up, sleeps, and then corrects the tick count. Any interrupt can end the sleep early. Deeper sleep modes stop SysTick's clock, so they need a low-power timer and port-specific code.

## Pitfalls

- `pdMS_TO_TICKS` truncates: below 1000 Hz a short delay can become 0 ticks.
- Raising the tick rate for precision. Overhead grows; use a hardware timer for fine timing.
- Comparing `now >= deadline`, which fails at wrap.
- Expecting a debugger session or a peripheral clock to behave the same in sleep; check the low-power section of the reference manual (RM0390 for STM32F446).

## Related

- [[software-timers]]
- [[low-power-modes]]
- [[timers-and-counters]]
- [[deadline-and-jitter]]
- [[snippet-millis-timeout-wraparound]]
- [[context-switch]]

Chapter: `tb-4-17-rtos-fundamentals-and-freertos`.

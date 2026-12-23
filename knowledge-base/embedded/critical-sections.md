---
id: kb-critical-sections
title: "Critical sections"
type: note
domain: embedded
tags: [embedded, interrupts, concurrency]
difficulty: 3
status: draft
prerequisites: [kb-isr-design-rules, kb-nvic]
next: [kb-race-conditions]
verified: false
updated: 2026-12-23
aliases: [interrupt masking]
sources: [tb-4-05-interrupts-and-exceptions, tb-4-17-rtos-fundamentals-and-freertos]
---

# Critical sections

A critical section is a short region that runs without being interrupted by any code that touches the same data, so a multi-step update appears atomic.

## Essentials

On a single-core Cortex-M the simplest form masks interrupts. Save and restore the previous mask so that sections nest.

```c
#include <stdint.h>
#include "stm32f446xx.h"

static uint32_t total;
static uint32_t samples;

void stats_add(uint32_t x)
{
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    total += x;
    samples++;              /* both change together */
    __set_PRIMASK(primask); /* restore, do not blindly enable */
}
```

| Tool | Blocks | Use when |
|---|---|---|
| `PRIMASK` | all configurable-priority interrupts | very short sections |
| `BASEPRI` (M3/M4 and up, not M0) | priority numbers greater than or equal to its value; 0 means off | urgent interrupts must keep running |
| disable one IRQ (interrupt request) in the NVIC (Nested Vectored Interrupt Controller) | one source | only that ISR shares the data |
| mutex | other tasks, not ISRs | long sections under an RTOS (real-time operating system) |
| atomics (`LDREX`/`STREX`) | nothing; retries instead | single-word counters and flags |

Worst-case interrupt latency grows by the longest time interrupts are masked, so measure the longest section.

## Pitfalls

- Ending with `__enable_irq()`: inside an outer section this re-enables interrupts too early.
- Protecting only the writer. A reader of a multi-word value needs protection too, or it sees a torn value.
- Calling functions of unknown duration, or waiting for something that needs an interrupt (a millisecond tick), while masked: deadlock.
- Expecting `PRIMASK` to stop another core or a direct memory access (DMA) controller. It does neither.
- Using an RTOS mutex from an ISR.

## Related

- [[race-conditions]]
- [[atomic-operations-and-barriers]]
- [[isr-design-rules]]
- [[nvic]]
- [[mutex-vs-semaphore]]
- [[reentrancy]]

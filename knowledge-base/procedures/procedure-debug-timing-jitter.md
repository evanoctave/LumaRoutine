---
id: kb-procedure-debug-timing-jitter
title: "Procedure: debug timing jitter"
type: procedure
domain: rtos
tags: [procedure, jitter, real-time, latency]
difficulty: 4
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [jitter hunting]
sources: [tb-4-05-interrupts-and-exceptions, tb-4-24-firmware-optimization]
---

# Procedure: debug timing jitter

## When to use
A periodic action (control loop, sample, pulse) does not happen at a constant interval, or a deadline is missed occasionally. Jitter is the variation of an event's time around its intended time.

## What you need
Scope or logic analyzer with pulse-width statistics, spare GPIO pins, debug probe, the required tolerance as a number.

Safety: if the loop drives a motor or power stage, test with the load disconnected or current-limited.

## Decision path
```mermaid
flowchart TD
  A["Jitter too high"] --> B{"Hardware timer generates the edge?"}
  B -->|no| C["Move timing into timer or DMA"]
  B -->|yes| D{"ISR entry delayed?"}
  D -->|yes| E["Masking or higher priority work"]
  D -->|no| F{"Execution time varies?"}
  F -->|yes| G["Code paths, caches, flash, locks"]
  F -->|no| H["Clock source or measurement"]
```

## Steps
1. **Write the requirement:** period, allowed deviation, deadline.
2. **Instrument:** set a pin high on entry and low on exit of the handler or task. Capture thousands of cycles with persistence or statistics. Healthy: worst case inside tolerance. Record min, max, not average.
3. **Count cycles** inside the chip with the Data Watchpoint and Trace (DWT) counter (Cortex-M3/M4):

```c
#include "stm32f446xx.h"

static void cyccnt_init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

static uint32_t cycles_since(uint32_t start)
{
    return DWT->CYCCNT - start; /* unsigned: survives one wrap */
}
```

At 180 MHz one cycle is about 5.6 ns and the counter wraps after about 23.9 s.
4. **Entry delay:** toggle a pin from the timer's output compare and compare it with the handler's pin. Variation points to disabled interrupts, `BASEPRI` critical sections, equal or higher priority handlers, or flash wait states ([[interrupt-latency]]).
5. **Find the blocker:** give each suspect interrupt its own pin and look for overlap with late cycles.
6. **Execution time:** compare min and max durations. Look at data-dependent loops, `printf`, mutex waits ([[priority-inversion]]), lazy floating-point stacking.
7. **Fix in order:** hardware generates the edge; raise priority of the critical handler; shorten critical sections and other handlers; defer work to tasks; use a timer-based delay such as `vTaskDelayUntil` instead of `vTaskDelay`.
8. **Verify** under worst-case load, for long enough to see rare events.

## Healthy result
The maximum observed deviation is inside tolerance with margin, under load, and you can name the largest contributor.

## Common dead ends
- Raising every priority.
- Delay loops tuned by trial and error.
- Judging from a debugger with breakpoints, which stops time.

## Pitfalls
- Internal RC oscillators drift with temperature; that is frequency error, not jitter ([[crystal-oscillators]]).
- On Cortex-M a numerically lower priority value is more urgent ([[nvic]]).

## Related
[[deadline-and-jitter]], [[real-time-control-loop-design]], [[rate-monotonic-scheduling]], [[critical-sections]], [[timers-and-counters]], [[procedure-measure-with-oscilloscope]]

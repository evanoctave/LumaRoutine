---
id: kb-real-time-control-loop-design
title: "Real-time control loop design"
type: note
domain: robotics
tags: [real-time, timing, firmware]
difficulty: 4
status: draft
prerequisites: [kb-discrete-time-control, kb-interrupt-latency]
next: []
verified: false
updated: 2026-12-23
aliases: [control loop timing, loop jitter]
sources: [tb-7-01-feedback-control-and-pid, tb-4-06-timers-and-pwm, tb-4-17-rtos-fundamentals-and-freertos]
---

# Real-time control loop design

A real-time control loop must run once per period $T$, finish before its deadline, and do so with little variation (jitter). The controller maths assumes this; the firmware has to guarantee it.

```
tick        |---- T ----|---- T ----|
sample      ^           ^           ^        (timer-triggered)
compute      ###         ####        ###
output          ^            ^          ^    jitter = variation of these instants
```

**Structure**

1. A hardware timer paces the loop. Trigger the analog-to-digital converter (ADC) from the timer where possible, so sampling does not depend on software.
2. In the handler or highest-priority task: read, compute, write. No blocking calls, no logging, no heap.
3. Publish telemetry into a ring buffer; a lower-priority context sends it.
4. Apply the output at a consistent point: immediately (lowest delay) or at the next tick (constant one-period delay).

| Pacing method | Jitter source | Verdict |
|---|---|---|
| `delay(T)` after the work | period = T + work time | drifts; avoid |
| Superloop polling a tick | longest other task | fine for slow loops |
| RTOS periodic delay-until | tick resolution, higher priorities | good to tick rate |
| Timer interrupt | interrupt latency, critical sections | best for fast loops |

Here RTOS means real-time operating system. In FreeRTOS use `vTaskDelayUntil`, not `vTaskDelay`, for a fixed period.

**Measure it.** Toggle a pin at entry and exit and watch it on an oscilloscope or logic analyzer, or read the Cortex-M4 cycle counter (`DWT->CYCCNT`, after setting `TRCENA` in `CoreDebug->DEMCR` and `CYCCNTENA` in `DWT->CTRL`). Record the maximum, not the average, and count missed deadlines.

**Fail safe:** check sensor freshness and range, limit the output, and kick the watchdog only when the loop actually completed with sane data.

## Pitfalls

- Feeding the watchdog from a timer that keeps running after the control code hangs.
- Using a nominal `dt` while overruns occur.
- Multi-word setpoints updated by another context without protection (torn reads).
- `printf` inside the loop.
- A slow I2C read in the fast path; a stuck bus then stalls control.
- Using `double` on a single-precision floating-point unit, which drops to software routines.

## Related

- [[discrete-time-control]]
- [[deadline-and-jitter]]
- [[rate-monotonic-scheduling]]
- [[isr-design-rules]]
- [[critical-sections]]
- [[watchdog-timers]]
- [[ring-buffer]]
- [[floating-point-units]]
- [[procedure-debug-timing-jitter]]

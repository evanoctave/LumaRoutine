---
id: kb-deadline-and-jitter
title: "Deadline and jitter"
type: note
domain: rtos
tags: [rtos, timing, real-time]
difficulty: 2
status: draft
prerequisites: [kb-rtos-vs-bare-metal]
next: [kb-rate-monotonic-scheduling]
verified: false
updated: 2026-12-23
aliases: ["hard real-time", "latency", "WCET"]
sources: [tb-4-17-rtos-fundamentals-and-freertos, tb-4-06-timers-and-pwm]
---

# Deadline and jitter

A deadline is the latest time by which a result must be ready, measured from the event or period start that released the job. Jitter is the variation of a timing instant, such as a start, a sample or an output edge, from one period to the next.

| Term | Meaning |
|---|---|
| Release | moment the job becomes ready |
| Latency | release (or event) to start of the response |
| Response time | release to completion |
| WCET | worst-case execution time of the code alone |
| Hard / firm / soft | a miss is a system failure / the late result is useless / value degrades |

```text
ideal    |         |         |
actual   |          |       |
          ^0       ^+d1    ^-d2      peak-to-peak jitter = max - min offset
```

A periodic job meets its deadline $D$ only if the **worst** response time satisfies $R_{max} \le D$. Averages are irrelevant.

Sources of jitter: interrupts and higher-priority tasks, interrupts masked in critical sections, flash wait states and caches, variable code paths, tick granularity.

Reduce it, most effective first:

1. Let hardware do the timed action: a timer triggers the analog-to-digital converter (ADC) or drives the pin, and direct memory access (DMA) moves the data.
2. Put it in a high-priority ISR with little code.
3. Shorten critical sections and remove unbounded loops.
4. Give the task a high priority and periodic release (`vTaskDelayUntil`).

Measure with a GPIO toggle on a logic analyzer or oscilloscope, under load, over a long capture; record the maximum.

## Pitfalls

- Reporting mean latency.
- Measuring on an idle system.
- Treating the longest observed time as a proven WCET; it is only a lower bound on it.
- Printing inside the measured path.
- Timing with `vTaskDelay` in a loop, which accumulates drift.

## Related

- [[procedure-debug-timing-jitter]]
- [[interrupt-latency]]
- [[rate-monotonic-scheduling]]
- [[rtos-tick-and-tickless]]
- [[logic-analyzer-basics]]
- [[real-time-control-loop-design]]
- [[input-capture]]

Chapter: `tb-4-17-rtos-fundamentals-and-freertos`.

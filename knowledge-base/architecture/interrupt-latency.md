---
id: kb-interrupt-latency
title: Interrupt Latency
type: note
domain: architecture
tags: [interrupts, real-time, timing]
difficulty: 3
status: draft
prerequisites: [kb-cortex-m-exception-model]
next: [kb-isr-design-rules]
verified: false
updated: 2026-12-23
aliases: [IRQ latency]
sources: [tb-4-05-interrupts-and-exceptions]
---

# Interrupt Latency

Interrupt latency is the time from a hardware event to the first useful instruction of its handler. Jitter is the variation in that time. A real-time design is judged on the worst case, not the average.

For Cortex-M3 and M4 with zero-wait-state memory, Arm quotes **12 cycles** from interrupt request to the start of the handler (register stacking and vector fetch included), and 6 cycles when tail-chaining from one handler to the next. Cortex-M0 is 16 and M0+ is 15. At 180 MHz, 12 cycles is $12 / 180\,\text{MHz} \approx 66.7$ ns.

Worst case for a given interrupt:

$$L = t_{disabled} + t_{higher} + t_{entry} + t_{memory} + t_{prologue}$$

| Term | Source | Reduce by |
|---|---|---|
| $t_{disabled}$ | longest [[critical-sections|critical section]] that masks it (`PRIMASK`, `BASEPRI`) | short sections, BASEPRI |
| $t_{higher}$ | handlers of higher or equal priority already running or pending | short handlers, correct priorities |
| $t_{entry}$ | 12 cycles on M3/M4 | fixed |
| $t_{memory}$ | flash wait states, bus contention with DMA | code and vectors in RAM |
| $t_{prologue}$ | compiler pushes, flag checks, FPU context save | simple handler |

Measuring: set a GPIO (general-purpose input/output) pin as the first handler statement and compare it with the trigger edge on a logic analyzer or oscilloscope. The result includes the pin write itself. Alternatively, read the timer that raised the interrupt: its count since the update event is the latency in timer ticks.

A polling loop has latency up to one full loop iteration; see [[interrupts-vs-polling]].

## Pitfalls

- Quoting 12 cycles as the system's latency while some code disables interrupts for microseconds.
- Calling `printf` or busy-waiting inside a handler, delaying every equal and lower priority interrupt.
- Forgetting flash wait states and first-use flash cache misses.
- Measuring a few hundred events and calling the maximum seen the worst case.

## Related

[[cortex-m-exception-model]] · [[nvic]] · [[isr-design-rules]] · [[deadline-and-jitter]] · [[logic-analyzer-basics]] · [[procedure-debug-timing-jitter]]

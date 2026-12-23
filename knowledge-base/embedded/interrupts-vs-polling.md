---
id: kb-interrupts-vs-polling
title: "Interrupts vs polling"
type: note
domain: embedded
tags: [embedded, interrupts]
difficulty: 2
status: draft
prerequisites: [kb-memory-mapped-io]
next: [kb-isr-design-rules, kb-dma]
verified: false
updated: 2026-12-23
aliases: [polling]
sources: [tb-4-05-interrupts-and-exceptions, tb-4-22-firmware-architecture-patterns]
---

# Interrupts vs polling

Polling means code repeatedly asks a peripheral whether something happened. An interrupt means the hardware suspends the current code and calls a handler when it happens. Direct memory access (DMA) is the third option: hardware moves the data and interrupts only for whole blocks.

## Essentials

| Question | Polling | Interrupt | DMA |
|---|---|---|---|
| Latency | up to one loop period | short, bounded by masking and priorities | data moved with no software in the path |
| CPU cost when idle | constant | none | none |
| Complexity | lowest | shared-data hazards | buffer ownership, more setup |
| Best for | slow, regular or very fast tight transfers | sporadic events | streams |

CPU load of an interrupt source:

$$\text{load} = \frac{f_{irq} \times N_{cycles}}{f_{CPU}}$$

where $N_{cycles}$ includes entry and exit. At 100 kHz, 200 cycles per event and a 180 MHz clock the load is 11.1 %. On a Cortex-M4 with zero-wait-state memory, entry alone takes 12 cycles.

Polling is safe only if the worst-case loop time is shorter than the time the hardware can hold the event. A universal asynchronous receiver-transmitter (UART) without a FIFO (first-in, first-out buffer) at 115200 baud, 10 bits per frame, delivers a byte every 86.8 µs: a loop that takes longer loses data.

## Pitfalls

- Believing interrupts are always faster. At very high event rates, entry and exit overhead can consume the processor.
- Polling with no timeout, so a missing device hangs the system.
- Enabling an interrupt before the handler's data structures are initialised.
- Forgetting to clear the peripheral flag, so the handler re-enters forever and the main loop starves.
- Mixing both on one flag, so whichever reads first steals the event.

## Related

- [[isr-design-rules]]
- [[nvic]]
- [[dma]]
- [[superloop-architecture]]
- [[event-driven-firmware]]
- [[interrupt-latency]]
- [[uart]]

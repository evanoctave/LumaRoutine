---
id: kb-isr-design-rules
title: "ISR design rules"
type: note
domain: embedded
tags: [embedded, interrupts, concurrency]
difficulty: 3
status: draft
prerequisites: [kb-interrupts-vs-polling, kb-volatile-keyword]
next: [kb-critical-sections, kb-nvic]
verified: false
updated: 2026-12-23
aliases: [interrupt service routine, interrupt handler]
sources: [tb-4-05-interrupts-and-exceptions, tb-4-22-firmware-architecture-patterns]
---

# ISR design rules

An interrupt service routine (ISR) is a function the hardware calls asynchronously. Keep it short: acknowledge the hardware, capture what cannot wait, hand the rest to the main loop or a task, and return.

## Essentials

1. Clear or consume the interrupt source.
2. Bounded run time: no delays, no waiting on flags, no unbounded loops.
3. No blocking calls, no `malloc`, no `printf`.
4. Call only functions that are reentrant or documented as interrupt-safe.
5. Share data through a single-writer queue or an atomic flag, or protect it with a [[critical-sections|critical section]].
6. In an RTOS (real-time operating system), use only the interrupt-safe API (FreeRTOS: names ending `FromISR`).

```c
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>

static _Atomic uint32_t events;

void on_timer_interrupt(void)        /* ISR side: post and leave */
{
    atomic_fetch_add_explicit(&events, 1u, memory_order_release);
}

bool take_events(uint32_t *count)    /* main-loop side */
{
    *count = atomic_exchange_explicit(&events, 0u, memory_order_acquire);
    return *count != 0u;
}
```

A counter, unlike a `bool` flag, shows when the main loop has fallen behind.

On Cortex-M a handler is an ordinary C function: the hardware stacks `r0`-`r3`, `r12`, `lr`, `pc` and `xPSR`. Its name must match the vector table entry exactly.

## Pitfalls

- A misspelled handler name: the weak default handler runs instead, usually an endless loop.
- `volatile` used as if it made `count++` atomic.
- Testing a flag and then clearing it in two steps, losing an event that arrives between them.
- Floating-point or large local buffers in handlers, which raise stack usage at the worst moment.
- Debug printing inside the handler, which changes the timing you are investigating.
- Nested interrupts not counted in the worst-case stack depth.

## Related

- [[nvic]]
- [[critical-sections]]
- [[interrupt-safe-apis]]
- [[reentrancy]]
- [[ring-buffer]]
- [[lock-free-spsc-queue]]
- [[cortex-m-exception-model]]
- [[stack-usage-analysis]]

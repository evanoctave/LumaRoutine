---
id: kb-superloop-architecture
title: Superloop Architecture
type: note
domain: embedded
tags: [architecture, scheduling, bare-metal]
difficulty: 1
status: draft
prerequisites: []
next: [kb-event-driven-firmware]
verified: false
updated: 2026-12-23
aliases: [superloop, main loop, bare-metal loop]
sources: [tb-4-22-firmware-architecture-patterns]
---

# Superloop Architecture

A superloop is firmware structured as initialization followed by an endless loop that runs each task in turn, with interrupts handling urgent hardware events. It needs no operating system, uses one stack, and is easy to reason about while every task is short.

## Timing

A task never preempts another (only interrupts do), so the worst-case delay before a given task runs again is about one full pass:

$$t_{response} \le \sum_i t_{i,\,max} + t_{interrupts}$$

One 200 ms blocking call makes **every** task 200 ms late.

## Non-blocking periodic tasks

Unsigned subtraction stays correct when the millisecond counter wraps, provided intervals are shorter than $2^{32}$ ms (about 49.7 days).

```c
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint32_t period_ms;
    uint32_t last_ms;
} periodic_t;

bool periodic_due(periodic_t *p, uint32_t now_ms)
{
    if ((uint32_t)(now_ms - p->last_ms) < p->period_ms) {
        return false;
    }
    p->last_ms += p->period_ms;   /* no cumulative drift */
    return true;
}
```

```text
for (;;) {
    now = millis();
    if (periodic_due(&sample, now)) sample_sensor();
    if (periodic_due(&blink, now))  toggle_led();
    comms_poll();                 // returns immediately if nothing to do
}
```

Long operations become state machines that do one step per pass.

## Pitfalls

- `delay()` inside a task.
- `if (now >= deadline)`: breaks when the counter wraps.
- `last_ms += period_ms` after a long stall runs the task several times back to back to catch up. Use `last_ms = now_ms` if that is harmful.
- Sharing variables with interrupt handlers without `volatile` and, for multi-word or read-modify-write access, a critical section.
- Growing until timing depends on which branches happen to execute. That is the time to consider an event queue or a real-time operating system (RTOS).

## Related

- [[event-driven-firmware]]
- [[rtos-vs-bare-metal]]
- [[state-machines]]
- [[interrupts-vs-polling]]
- [[isr-design-rules]]
- [[snippet-millis-timeout-wraparound]]

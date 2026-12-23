---
id: kb-event-driven-firmware
title: Event-Driven Firmware
type: note
domain: embedded
tags: [architecture, events, state-machine]
difficulty: 2
status: draft
prerequisites: [kb-superloop-architecture]
next: [kb-event-queues]
verified: false
updated: 2026-12-23
aliases: [event loop, run to completion]
sources: [tb-4-22-firmware-architecture-patterns]
---

# Event-Driven Firmware

In event-driven firmware, interrupt service routines (ISRs) and timers only record **what happened** as events in a queue; the main loop takes one event at a time and dispatches it to a handler that runs to completion without blocking. When the queue is empty the processor sleeps.

```
 ISR (button) --\
 ISR (UART rx) --+--> event queue --> dispatch --> state machine handlers
 timer tick ----/                        |
                                     empty: WFI (sleep)
```

UART is a universal asynchronous receiver-transmitter; `WFI` is the Wait For Interrupt instruction.

## Dispatch

```c
#include <stdint.h>

typedef enum { EV_BUTTON, EV_RX_BYTE, EV_TIMEOUT } event_type_t;
typedef struct { event_type_t type; uint8_t data; } event_t;

typedef enum { ST_IDLE, ST_ACTIVE } state_t;

state_t handle(state_t s, const event_t *e)
{
    switch (s) {
    case ST_IDLE:
        return (e->type == EV_BUTTON) ? ST_ACTIVE : ST_IDLE;
    case ST_ACTIVE:
        return (e->type == EV_TIMEOUT) ? ST_IDLE : ST_ACTIVE;
    }
    return ST_IDLE;
}
```

The handler is a pure function of state and event, so it runs in host unit tests with no hardware.

## Compared

| | Superloop polling | Event-driven | RTOS tasks |
|---|---|---|---|
| Preemption between activities | No | No | Yes |
| Stacks | One | One | One per task |
| Sleeps naturally | No | Yes | Yes (idle task) |
| Long computation | Delays all | Delays all | Can be preempted |

RTOS means real-time operating system.

## Pitfalls

- A full queue silently dropping events. Decide the policy, count drops and size from the worst burst.
- A handler that blocks or busy-waits. Split it: start the operation, return, react to the completion event.
- Posting from several interrupt priorities into a single-producer queue; that needs a critical section or a multi-producer design.
- Stale events: a timeout already queued when the operation completed. Tag timers with an identifier and ignore old ones.
- Sleeping between the "queue empty" check and `WFI` without masking, which loses a wake-up (see [[low-power-modes]]).

## Related

- [[superloop-architecture]]
- [[event-queues]]
- [[state-machines]]
- [[table-driven-state-machines]]
- [[ring-buffer]]
- [[isr-design-rules]]
- [[low-power-modes]]

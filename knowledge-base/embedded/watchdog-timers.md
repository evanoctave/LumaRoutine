---
id: kb-watchdog-timers
title: Watchdog Timers
type: note
domain: embedded
tags: [watchdog, reliability, reset]
difficulty: 2
status: draft
prerequisites: [kb-timers-and-counters]
next: [kb-reset-sources]
verified: false
updated: 2026-12-23
aliases: [watchdog, IWDG, WWDG]
sources: [tb-4-09-watchdogs-and-fault-handling]
---

# Watchdog Timers

A watchdog is a hardware down-counter that resets the chip unless software reloads it ("kicks" or "feeds" it) in time. It does not detect bugs; it detects that the code which is supposed to feed it stopped running as expected, and restores a known state.

## The two STM32F446 watchdogs

| | Independent watchdog (IWDG) | Window watchdog (WWDG) |
|---|---|---|
| Clock | Internal low-speed oscillator (LSI), 32 kHz nominal, 17 to 47 kHz (datasheet DS10693) | Peripheral clock PCLK1 |
| Survives main clock failure | Yes | No |
| Early refresh | Allowed | Causes reset (the "window") |
| Early warning interrupt | No | Yes |
| Use | Last-resort hang recovery | Checking that timing is correct, not only alive |

IWDG timeout, with prescaler $P \in \{4, 8, \dots, 256\}$ and 12-bit reload value $RL$:

$$t = \frac{(RL+1)\,P}{f_{LSI}}$$

For $P=64$, $RL=999$: 2.0 s nominal, but anywhere from about 1.36 s (47 kHz) to 3.76 s (17 kHz). Feed with margin against the **shortest** value.

## Feed only when the whole system is healthy

```c
#include <stdbool.h>
#include <stdint.h>

enum { ALIVE_SENSOR = 1u << 0, ALIVE_COMMS = 1u << 1, ALIVE_ALL = 3u };

static uint32_t alive_bits;

void health_check_in(uint32_t bit) { alive_bits |= bit; }

/* Call from one place. Returns true when the caller should feed the watchdog.
 * With preemption or interrupts, protect alive_bits with a critical section. */
bool health_should_feed(void)
{
    if ((alive_bits & ALIVE_ALL) != ALIVE_ALL) {
        return false;
    }
    alive_bits = 0u;
    return true;
}
```

## Pitfalls

- Feeding from a periodic timer interrupt: the interrupt keeps firing while the main loop is deadlocked.
- Choosing a timeout shorter than the slowest legitimate operation, such as erasing a large flash sector.
- Forgetting that the watchdog keeps counting while the core is halted in the debugger. On STM32, freeze it through the DBGMCU (debug MCU) freeze registers.
- Once started, the IWDG cannot be stopped by software until a reset. It also keeps running in Stop and Standby, so plan wake-ups to feed it.
- Recovering silently. Record the reset cause, or a watchdog reset loop goes unnoticed.

## Related

- [[reset-sources]]
- [[defensive-firmware-programming]]
- [[error-handling-in-firmware]]
- [[low-power-modes]]
- [[heartbeat-and-liveness]]
- [[software-timers]]

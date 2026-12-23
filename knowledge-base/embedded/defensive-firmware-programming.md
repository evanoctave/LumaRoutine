---
id: kb-defensive-firmware-programming
title: Defensive Firmware Programming
type: note
domain: embedded
tags: [reliability, assertions, design]
difficulty: 2
status: draft
prerequisites: []
next: [kb-error-handling-in-firmware]
verified: false
updated: 2026-12-23
aliases: [defensive programming, fault tolerance]
sources: [tb-4-09-watchdogs-and-fault-handling, tb-4-22-firmware-architecture-patterns]
---

# Defensive Firmware Programming

Defensive firmware programming assumes that inputs, buses, power and sometimes your own code will misbehave, and arranges for each failure to be detected, contained and reported, not allowed to spread. It is not adding `if` statements everywhere: it is choosing where trust boundaries are and what happens when an assumption breaks.

## Practices

| Threat | Defence |
|---|---|
| External data (bus, radio, stored) | Validate length and range before use |
| Peripheral never becomes ready | Every wait loop has a timeout |
| Impossible state | `default` case and assertion |
| Hang | Watchdog fed only on proven progress |
| Stack overflow | Size analysis, guard region or stack limit check |
| Silent corruption | CRC (cyclic redundancy check) on stored and transmitted data |
| Dangerous outputs | Safe state on reset, fault and lost communication |

## Bounded waiting

```c
#include <stdbool.h>
#include <stdint.h>

bool wait_flag(const volatile uint32_t *reg, uint32_t mask,
               uint32_t (*now_ms)(void), uint32_t timeout_ms)
{
    uint32_t start = now_ms();
    while ((*reg & mask) == 0u) {
        if ((uint32_t)(now_ms() - start) >= timeout_ms) {
            return (*reg & mask) != 0u;   /* re-check: we may have been preempted */
        }
    }
    return true;
}
```

The tick must still advance in the caller's context: a millisecond tick interrupt cannot run inside an equal or higher priority handler or with interrupts masked.

## Assertions versus error handling

Assert conditions that only a programming bug can violate. Handle conditions the world can cause (noise, unplugged sensor). Keep a fault action in release builds: record file and line or a code, make outputs safe, reset.

## Pitfalls

- `assert()` with side effects, removed by `NDEBUG`.
- Retrying forever, which turns a fault into a hang.
- Range-checking an index after using it.
- Outputs (motor, heater) left active while in a fault loop or under a debugger halt. Make hardware safe by default with pull resistors.
- Masking faults so the device limps on with corrupt state.
- Checks never exercised. Inject the fault and watch the response.

## Related

- [[error-handling-in-firmware]]
- [[watchdog-timers]]
- [[input-validation]]
- [[fail-fast-vs-fail-safe]]
- [[design-by-contract]]
- [[pull-up-pull-down-resistors]]
- [[stack-overflow-detection]]

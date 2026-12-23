---
id: kb-firmware-testing-strategies
title: Firmware Testing Strategies
type: note
domain: embedded
tags: [testing, hil, unit-test]
difficulty: 2
status: draft
prerequisites: [kb-hardware-abstraction-layers]
next: [kb-testing-pyramid]
verified: false
updated: 2026-12-23
aliases: [HIL, host testing, firmware tests]
sources: [tb-4-23-firmware-testing]
---

# Firmware Testing Strategies

Firmware testing checks behaviour at several levels, because no single one is both fast and faithful. Put as much logic as possible where tests run in seconds on the development computer, and keep hardware tests for what only hardware can show.

## Levels

| Level | Runs on | Finds | Misses |
|---|---|---|---|
| Static analysis, compiler warnings | Host | Many defects without execution | Behaviour |
| Host unit tests with fakes | Host | Logic, parsing, state machines, arithmetic | Target sizes, timing, peripherals |
| Emulator or simulator (QEMU) | Host | Startup, linker layout, core behaviour | Unmodelled peripherals, real timing |
| On-target tests | Board | Drivers, registers, interrupts | External world |
| Hardware-in-the-loop (HIL) | Board plus a test rig driving its pins and buses | System behaviour, fault injection | Field conditions |

## Make logic testable

Pass time and inputs in; do not read them inside.

```c
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>

static bool timed_out(uint32_t now, uint32_t start, uint32_t limit)
{
    return (uint32_t)(now - start) >= limit;
}

int main(void)
{
    assert(!timed_out(105u, 100u, 10u));
    assert(timed_out(110u, 100u, 10u));
    assert(timed_out(5u, UINT32_MAX - 4u, 10u)); /* across wrap */
    return 0;
}
```

Run host tests with `-fsanitize=address,undefined`.

## What to inject

Power loss during writes, bus stuck or not acknowledging, truncated and corrupted frames, full queues, boundary values, counter wrap, repeated resets.

## Pitfalls

- Trusting host results for type widths: `long` and pointers differ between a 64-bit host and a 32-bit target. Use fixed-width types.
- Fakes that always succeed, so error paths never run.
- Assuming an emulator models a peripheral. Check what the QEMU machine actually implements.
- Debug-build-only testing; optimization changes timing and exposes missing `volatile` and undefined behaviour.
- Manual "it blinked" checks that are never repeated. Script them.
- Claiming hardware validation for something only run on the host.

## Related

- [[testing-pyramid]]
- [[hardware-abstraction-layers]]
- [[test-driven-development]]
- [[sanitizers]]
- [[static-analysis-tools]]
- [[continuous-integration]]
- [[semihosting]]
- [[fixed-width-integers]]

---
id: kb-design-for-test-and-bring-up
title: Design for Test and Board Bring-Up
type: note
domain: pcb
tags: [bring-up, dft, testing]
difficulty: 3
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [DFT, board bring-up]
sources: [tb-5-15-hardware-troubleshooting-and-bring-up, tb-5-13-pcb-design-with-kicad]
---

# Design for Test and Board Bring-Up

Design for test means adding, at schematic time, the hooks that let you prove each part of a board works and find which part does not. Bring-up is the first powering and staged verification of new hardware: change one thing at a time and check it before the next.

## Hooks to design in

| Hook | Buys you |
|---|---|
| Test points on every rail and ground | Fast voltage checks, safe probe contact |
| Removable 0 ohm link or jumper after each regulator | Power the regulator alone; insert an ammeter |
| Debug header and a serial console | Programming and visibility |
| One LED and a spare GPIO (general-purpose input/output) | Heartbeat; timing markers for a scope |
| Test points on buses | Logic-analyzer clips |

## Staged bring-up

1. Inspect: orientation, shorts, missing parts.
2. Unpowered: resistance from each rail to ground.
3. Power from a current-limited supply; watch current and heat.
4. Check every rail, then reset level, then clock.
5. Connect the debugger and read the device identification.
6. Blink, then console, then one peripheral at a time. Record every result.

## Firmware support

A self-test table keeps results explicit and continues after a failure:

```c
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

struct self_test { const char *name; bool (*run)(void); };

static size_t run_self_tests(const struct self_test *t, size_t n)
{
    size_t failed = 0;
    for (size_t i = 0; i < n; i++) {
        bool ok = t[i].run();
        printf("%s: %s\n", t[i].name, ok ? "PASS" : "FAIL");
        failed += ok ? 0u : 1u;
    }
    return failed;
}

static bool ram_word_check(void)
{
    volatile unsigned word = 0xA5A5A5A5u;
    return word == 0xA5A5A5A5u;
}

int main(void)
{
    const struct self_test tests[] = { { "ram word", ram_word_check } };
    return run_self_tests(tests, sizeof tests / sizeof tests[0]) != 0;
}
```

## Pitfalls

- First power from an unlimited source such as a battery.
- Flashing the whole application before anything basic is confirmed.
- Firmware that reuses the debug pins early, locking out the programmer; connecting under reset is the usual recovery.
- Changing two things between measurements.

## Related

- [[procedure-new-board-bring-up]]
- [[procedure-debug-power-rail]]
- [[bench-power-supply-usage]]
- [[multimeter-usage]]
- [[swd-and-jtag]]
- [[firmware-testing-strategies]]

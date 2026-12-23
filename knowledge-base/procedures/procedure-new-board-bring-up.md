---
id: kb-procedure-new-board-bring-up
title: "Procedure: bring up a new board"
type: procedure
domain: embedded
tags: [procedure, bring-up, hardware]
difficulty: 3
status: draft
prerequisites: []
next: [kb-procedure-debug-power-rail]
verified: false
updated: 2026-12-23
aliases: [board bring-up]
sources: [tb-5-15-hardware-troubleshooting-and-bring-up, tb-4-02-bare-metal-programming-and-startup]
---

# Procedure: bring up a new board

## When to use
A board (yours or bought) is about to be powered for the first time, or has been reworked. The goal is to prove one layer at a time: power, reset, debug port, clock, pins, peripherals.

## What you need
Schematic, datasheet and errata of every power and processor part, multimeter, current-limited bench supply, debug probe, oscilloscope or logic analyzer, a notebook.

Safety: 3.3 V logic and low-voltage DC supplies only, never mains. Set the current limit before connecting. Disconnect power before soldering.

## Decision path
```mermaid
flowchart TD
  A["Inspect, power off"] --> B{"Rail to ground shorted?"}
  B -->|yes| S["Find short before powering"]
  B -->|no| C["Power with current limit"]
  C --> D{"Rails and current sane?"}
  D -->|no| P["Power rail procedure"]
  D -->|yes| E{"Probe reads chip ID?"}
  E -->|no| R["Recover board procedure"]
  E -->|yes| F["Blink, clock, UART, buses"]
```

## Steps
1. **Inspect.** Check orientation of polarised parts, pin 1 of every IC, solder bridges, missing parts. Healthy: matches the assembly drawing. Otherwise rework now.
2. **Resistance check, unpowered.** Measure each rail to ground. Healthy: not near 0 ohm (a reading that climbs is capacitors charging). A dead short: check polarity of capacitors and diodes, then bridges.
3. **First power.** Set the supply to the input voltage and a limit somewhat above the expected draw, computed from the datasheets ([[power-budgeting]]). Healthy: the supply stays in constant-voltage mode and nothing gets warm. If it current-limits, switch off and go to [[procedure-debug-power-rail]].
4. **Measure every rail** at the load pins, not only at the regulator. Healthy: within the datasheet range of every part on that rail. Also check ripple with the scope.
5. **Reset and boot pins.** Healthy: reset (NRST on STM32) high and steady, BOOT0 low for boot from flash. A pulsing NRST points to power or a supervisor.
6. **Debug port.** Run `st-info --probe` or start OpenOCD ([[openocd-and-debug-probes]]). Healthy: the chip is identified; an STM32F446 reports device ID `0x421` (RM0390, debug support chapter). If not, see [[procedure-recover-unresponsive-board]].
7. **Minimal firmware.** Toggle one pin on the reset-default internal clock (16 MHz HSI on STM32F446). Healthy: the pin toggles at a rate you can explain. If not, check [[startup-code]] and the vector table.
8. **Clocks.** Enable the external oscillator and PLL with a timeout on each ready flag; output a clock on an MCO pin and measure it. Wrong frequency: recheck [[clock-trees-and-plls]] and crystal load capacitors.
9. **Console.** Bring up UART early ([[procedure-debug-uart-no-output]]).
10. **One peripheral at a time**, reading an identity register where one exists ([[procedure-debug-i2c-bus]], [[procedure-debug-spi-bus]], [[procedure-debug-can-bus]]).
11. **Record** rail voltages, idle current and every bodge in the board's log ([[lab-notebook-template]]).

## Common dead ends
- Debugging firmware while a rail is out of range.
- Writing the full driver stack before a single pin has toggled.
- Assuming the second board equals the first; repeat steps 1 to 4.

## Pitfalls
- A current limit set far above need lets a short burn a trace before you react.
- Forgetting an unpowered USB serial adapter can back-power the board through its I/O pins.
- Ignoring the errata sheet and chasing a documented silicon bug.

## Related
[[design-for-test-and-bring-up]], [[bench-power-supply-usage]], [[multimeter-usage]], [[oscilloscope-basics]], [[reset-sources]], [[schematic-design-practices]], [[procedure-read-a-datasheet]]

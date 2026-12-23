---
id: kb-schematic-design-practices
title: Schematic Design Practices
type: note
domain: pcb
tags: [schematic, review]
difficulty: 2
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [schematic review]
sources: [tb-5-12-schematics-datasheets-component-selection, tb-5-13-pcb-design-with-kicad]
---

# Schematic Design Practices

A schematic is the design's source code: it must be correct, and a reader must be able to check it without the author. Draw for review, not for compactness.

## Conventions

- One functional block per area or sheet: power, microcontroller, communications, sensors.
- Signal flow left to right; positive supplies up, grounds down.
- Meaningful net names (`I2C1_SCL`, `MOTOR_EN_N`); suffix active-low nets consistently.
- Every part has a reference designator, value, rating, footprint and manufacturer part number.
- Note design intent beside the circuit: "sets LED current to 5 mA".

## Microcontroller checklist (STM32F4)

| Item | Check |
|---|---|
| Supply pins | Every VDD and VDDA pin connected and decoupled |
| VCAP pins | Capacitor value and count from the part's datasheet (DS10693 for STM32F446) |
| NRST, BOOT0 | Reset filtering and a defined boot level (see application note AN4488) |
| Debug | SWD: PA13 (SWDIO), PA14 (SWCLK), ground, reset; PB3 (SWO) optional |
| Pin mux | Each alternate function exists on that pin; no two uses of one pin |
| Unused pins | State defined and documented |

SWD is Serial Wire Debug, the two-wire debug port.

## Review questions

- What happens at power-up, before firmware configures any pin? Gates of switches need pull resistors.
- Is every input within its absolute maximum, including when the other board is powered and this one is not?
- Are logic levels compatible in both directions?
- Are UART (universal asynchronous receiver/transmitter) TX and RX crossed correctly?
- Do I2C (Inter-Integrated Circuit) lines have pull-ups, exactly once per bus?

## Pitfalls

- Crossing wires that look connected, or connected wires without a junction dot.
- Silencing electrical rule check (ERC) warnings instead of understanding them.
- A transistor or regulator symbol whose pin numbering does not match the chosen package.
- Ratings omitted, so a 6.3 V capacitor lands on a 12 V rail.

## Related

- [[reading-datasheets]]
- [[pcb-layout-basics]]
- [[kicad-workflow]]
- [[design-for-test-and-bring-up]]
- [[pull-up-pull-down-resistors]]
- [[level-shifting]]
- [[procedure-read-a-datasheet]]
- [[margin-and-derating]]

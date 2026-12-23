---
id: kb-gpio-modes
title: "GPIO modes"
type: note
domain: embedded
tags: [embedded, gpio]
difficulty: 1
status: draft
prerequisites: [kb-memory-mapped-io]
next: [kb-open-drain-vs-push-pull, kb-pull-up-pull-down-resistors]
verified: false
updated: 2026-12-23
aliases: [pin modes]
sources: [tb-4-04-gpio]
---

# GPIO modes

A general-purpose input/output (GPIO) pin mode decides what is connected to the physical pin: the digital input buffer, the output driver, an internal peripheral, or the analog circuitry.

## Essentials (STM32F4, per RM0390)

| `MODER` bits | Mode | Use for |
|---|---|---|
| `00` | input | buttons, digital sensor outputs |
| `01` | general-purpose output | LEDs, chip selects, enables |
| `10` | alternate function | UART, SPI, I2C, timer pins (select number in `AFR`) |
| `11` | analog | analog-to-digital and digital-to-analog converter pins, unused pins |

Orthogonal settings:

- `OTYPER`: push-pull (0) or open-drain (1).
- `OSPEEDR`: output edge rate, four levels.
- `PUPDR`: none (`00`), pull-up (`01`), pull-down (`10`).
- `AFR[0]` covers pins 0-7, `AFR[1]` pins 8-15, four bits per pin.

Bring-up order:

1. Enable the port clock in `RCC->AHB1ENR` (reset and clock control).
2. Write the output value and alternate function number.
3. Set output type, speed and pull.
4. Switch `MODER` last, so the pin never drives a wrong level.

Which alternate function number maps to which peripheral is a table in the device datasheet (DS10693 for the STM32F446), not in the reference manual.

## Pitfalls

- After reset most pins are floating inputs, but PA13, PA14, PA15, PB3 and PB4 belong to the debug port. Overwriting PA13/PA14 can lock out the debugger until you connect under reset.
- Selecting alternate function mode but leaving `AFR` at 0.
- Choosing the highest speed "to be safe": fast edges add ringing and electromagnetic interference. Use the slowest setting that meets timing.
- Assuming every pin tolerates 5 V. Check the pin's type in the datasheet; tolerance does not apply in analog mode.
- Driving loads directly beyond the per-pin and total current limits in the datasheet. Use a transistor.
- Leaving unused pins floating in a low-power design.

## Related

- [[open-drain-vs-push-pull]]
- [[pull-up-pull-down-resistors]]
- [[register-access-patterns]]
- [[level-shifting]]
- [[mosfet-as-a-switch]]
- [[procedure-read-a-datasheet]]

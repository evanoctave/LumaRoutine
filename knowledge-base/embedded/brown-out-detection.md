---
id: kb-brown-out-detection
title: Brown-Out Detection
type: note
domain: embedded
tags: [power, reset, reliability]
difficulty: 2
status: draft
prerequisites: []
next: [kb-reset-sources]
verified: false
updated: 2026-12-23
aliases: [BOR, PVD, brownout]
sources: [tb-4-09-watchdogs-and-fault-handling, tb-4-25-low-power-design]
---

# Brown-Out Detection

A brown-out is a supply voltage sag that does not reach zero. Below its specified minimum a microcontroller may execute garbage or corrupt memory writes. A brown-out reset (BOR) circuit holds the chip in reset while the supply is under a threshold, with hysteresis so it does not chatter.

## Two mechanisms on STM32F446

| | BOR (brown-out reset) | PVD (programmable voltage detector) |
|---|---|---|
| Action | Resets and holds the chip | Raises an interrupt through EXTI (external interrupt controller) |
| Configured by | Option bytes (`BOR_LEV`, nonvolatile) | `PWR_CR` bits `PVDE`, `PLS` at run time |
| Purpose | Prevent execution out of spec | Early warning to save state |
| Status | `BORRSTF` in `RCC_CSR` | `PVDO` in `PWR_CSR` |

Threshold voltages are in datasheet DS10693. Power-on/power-down reset (POR/PDR) is separate and always present.

## Is there time to save?

For capacitance $C$ supplying load current $I$ while the voltage falls from the warning threshold $V_1$ to the minimum $V_2$ (constant-current approximation):

$$t \approx \frac{C\,(V_1-V_2)}{I}$$

Example with chosen values: $C=470$ µF, $V_1-V_2 = 0.5$ V, $I=50$ mA gives 4.7 ms. That is enough to program a few words into already erased flash, not enough to erase a sector. Measure the real hold-up time.

## Common causes

Motors, relays, radios and LEDs drawing current peaks; thin or long supply wires; weak USB ports; drained batteries with high internal resistance; a regulator in dropout; missing decoupling.

## Pitfalls

- Leaving BOR at the lowest setting while the clock speed or an external device needs more voltage.
- Looking for dips with a multimeter. It averages; use an oscilloscope with a single-shot trigger on the falling rail.
- Treating a brown-out reset as a software crash because nobody read the reset flags.
- External parts that stay half-powered or in a bad state while the microcontroller resets.
- Saving data in the PVD handler while other loads stay on. Shed them first.

## Related

- [[reset-sources]]
- [[decoupling-capacitors]]
- [[linear-voltage-regulators]]
- [[nonvolatile-storage]]
- [[oscilloscope-basics]]
- [[procedure-debug-power-rail]]

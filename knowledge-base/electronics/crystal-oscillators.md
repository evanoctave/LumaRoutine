---
id: kb-crystal-oscillators
title: Crystal oscillators
type: note
domain: electronics
tags: [clock, crystal, timing]
difficulty: 3
status: draft
prerequisites: [kb-capacitors]
next: [kb-clock-trees-and-plls]
verified: false
updated: 2026-12-23
aliases: [quartz crystal, HSE]
sources: [tb-4-19-stm32-development, tb-5-12-schematics-datasheets-component-selection]
---

# Crystal oscillators

A quartz crystal is a mechanical resonator that, with an amplifier inside the microcontroller and two load capacitors, produces an accurate clock. It is far more accurate than an internal resistor-capacitor (RC) oscillator, which matters for asynchronous serial links, Controller Area Network (CAN), USB and timekeeping. A packaged "oscillator" contains the amplifier and outputs a ready clock.

## Essentials

```
 OSC_IN ---+---[ XTAL ]---+--- OSC_OUT
           C1             C2
 GND ------+--------------+
```

The crystal is specified for a load capacitance $C_L$; with stray capacitance $C_s$:

$$C_L = \frac{C_1 C_2}{C_1+C_2} + C_s \;\Rightarrow\; C_1 = C_2 = 2(C_L - C_s)$$

For $C_L = 18$ pF and an assumed $C_s = 5$ pF: 26 pF, so fit about 27 pF.

Start-up requires amplifier transconductance well above the critical value (ESR is the crystal's equivalent series resistance, $C_0$ its shunt capacitance):

$$g_{m,crit} = 4\,ESR\,(2\pi f)^2 (C_0 + C_L)^2$$

At 8 MHz with 80 Ω, 7 pF and 18 pF this is about 0.51 mA/V. ST application note AN2867 gives the design method and the required gain margin.

Accuracy is in parts per million (ppm): 20 ppm is about 1.7 s per day. Watch crystals run at 32.768 kHz $= 2^{15}$ Hz.

On STM32, HSE means high-speed external clock: the `RCC_CR` register has `HSEON`, `HSERDY` and `HSEBYP` (bypass, for an external clock signal). The NUCLEO-F446RE by default takes 8 MHz from its on-board ST-LINK rather than a crystal (UM1724; check your board's solder bridges), so bypass mode applies.

## Pitfalls

- Capacitors equal to $C_L$, which gives the wrong frequency.
- Long traces or switching signals near the oscillator pins.
- Waiting for the ready flag forever; use a timeout and a fallback.
- Probing the pins with a normal probe, whose capacitance changes or stops oscillation.

## Related

- [[clock-trees-and-plls]]
- [[baud-rate-and-timing-error]]
- [[can-bit-timing]]
- [[capacitors]]
- [[pcb-layout-basics]]
- [[procedure-new-board-bring-up]]

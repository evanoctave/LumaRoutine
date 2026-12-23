---
id: kb-decoupling-capacitors
title: "Decoupling capacitors"
type: note
domain: electronics
tags: [electronics, power, pcb, noise]
difficulty: 2
status: draft
prerequisites: [kb-capacitors]
next: [kb-pcb-layout-basics, kb-emi-basics]
verified: false
updated: 2026-12-23
aliases: [bypass capacitor, decoupling, bulk capacitor]
sources: [tb-5-06-power-regulation, tb-5-09-signal-integrity]
---

# Decoupling capacitors

A decoupling (bypass) capacitor sits next to an integrated circuit's supply pin and supplies the fast current pulses the chip draws when it switches. Without it, the inductance of the supply wiring lets the local voltage dip and spike, causing resets, bad conversions and radiated noise.

## Rule of thumb, then the datasheet

- One 100 nF ceramic per supply pin, placed as close as possible.
- One bulk capacitor (several µF) per chip or board area.
- Analog supply pins often need their own capacitors and filtering.

The datasheet and hardware application note override these. STM32F4 parts also have a VCAP pin for the internal regulator that needs a specific capacitor value: see DS10693 and the ST hardware getting-started note for the exact package.

## Why placement matters

$$\Delta V = L\frac{di}{dt} \qquad f_{res} = \frac{1}{2\pi\sqrt{LC}}$$

A 10 mA step in 1 ns across 5 nH drops 50 mV. A 100 nF capacitor with 1 nH of total loop inductance resonates at about 15.9 MHz; above that, inductance dominates, so a smaller loop helps more than a larger value.

```
 good:  VDD pin --short-- [C] --via-- ground plane
 bad:   VDD pin ----long trace---- [C] ----long trace---- GND
```

## Pitfalls

- Capacitor on the schematic but centimetres away on the board.
- Routing so current reaches the pin before passing the capacitor, or sharing one via between several capacitors.
- Omitting them on a breadboard and then debugging "random" software faults.
- Ignoring DC-bias loss in small high-value ceramics ([[capacitors]]).
- Adding very large capacitance on a rail without checking inrush current and the regulator's stability limits.
- Forgetting sensors, level shifters and logic chips: they need decoupling too.

Textbook: `tb-5-06-power-regulation`, `tb-5-09-signal-integrity`.

## Related

- [[capacitors]]
- [[grounding-and-return-paths]]
- [[pcb-layout-basics]]
- [[emi-basics]]
- [[brown-out-detection]]
- [[linear-voltage-regulators]]

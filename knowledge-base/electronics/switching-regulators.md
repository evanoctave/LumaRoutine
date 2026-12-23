---
id: kb-switching-regulators
title: Switching regulators
type: note
domain: electronics
tags: [power, regulator, buck, boost]
difficulty: 3
status: draft
prerequisites: [kb-linear-voltage-regulators, kb-inductors]
next: [kb-power-budgeting]
verified: false
updated: 2026-12-23
aliases: [buck converter, boost converter, SMPS]
sources: [tb-5-06-power-regulation]
---

# Switching regulators

A switching regulator (switch-mode power supply, SMPS) converts voltage by switching a transistor on and off quickly and smoothing the result with an inductor and capacitors. Energy is stored and released rather than burned off, so efficiency is high even with a large voltage difference, and the output can be lower (buck), higher (boost) or either (buck-boost) than the input. The price is ripple, electromagnetic interference (EMI) and a layout-sensitive circuit.

## Essentials

Ideal relations in continuous conduction mode (inductor current never reaches zero), with duty cycle $D$ and switching frequency $f_{sw}$:

| Topology | Output | Buck inductor ripple |
|---|---|---|
| Buck | $V_{OUT} = D\,V_{IN}$ | $\Delta I_L = \dfrac{(V_{IN}-V_{OUT})\,D}{L\,f_{sw}}$ |
| Boost | $V_{OUT} = V_{IN}/(1-D)$ | |

Example: 12 V to 3.3 V, $L = 10$ µH, $f_{sw} = 500$ kHz gives $D = 0.275$ and $\Delta I_L \approx 0.48$ A. Peak inductor current is $I_{OUT} + \Delta I_L/2$.

```
 VIN --[ SW ]--+--[ L ]--+-- VOUT
               |         |
             diode or   COUT
             low switch  |
 GND ----------+---------+---
```

Choose the inductor so its saturation current exceeds the peak current with margin. Follow the regulator datasheet's layout: the loop that carries switched current (input capacitor, switches, ground return) must be as small as possible.

## Pitfalls

- Putting the input capacitor far from the regulator pins, which causes ringing, EMI and damaged parts.
- Selecting an inductor by inductance and resistance only; a saturating inductor's current spikes.
- Assuming the headline efficiency holds at microamp loads. Check the light-load curve and quiescent current.
- Feeding an analog-to-digital converter (ADC) reference directly from a switcher without filtering.
- Ignoring that a boost converter cannot disconnect its load: input reaches the output through the diode when switching stops (unless the part has load disconnect).
- Probing ripple with a long oscilloscope ground clip, which picks up switching noise that is not on the rail.

## Related

- [[linear-voltage-regulators]]
- [[inductors]]
- [[capacitors]]
- [[emi-basics]]
- [[pcb-layout-basics]]
- [[procedure-measure-with-oscilloscope]]

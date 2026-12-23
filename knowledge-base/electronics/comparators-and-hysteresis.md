---
id: kb-comparators-and-hysteresis
title: "Comparators and hysteresis"
type: note
domain: electronics
tags: [electronics, analog, digital, noise]
difficulty: 2
status: draft
prerequisites: [kb-op-amp-basics, kb-voltage-dividers]
next: [kb-debouncing]
verified: false
updated: 2026-12-23
aliases: [comparator, Schmitt trigger, hysteresis]
sources: [tb-5-05-operational-amplifiers]
---

# Comparators and hysteresis

A comparator outputs a logic level saying which of its two inputs is higher. Hysteresis gives it two thresholds, one for rising and one for falling, so noise on a slow signal cannot make the output chatter. A Schmitt-trigger logic input does the same with fixed thresholds.

## Behaviour

```
 Vin     ~~~~/\/\~~~  upper threshold VH
 ------- ... between: output keeps its state
 ------- ~~~~~~~~~~~  lower threshold VL
```

## Inverting comparator with hysteresis

Signal on the inverting input. The non-inverting input is fed by a reference $V_{ref}$ through resistance $R_{th}$ (for a divider, its [[thevenin-and-norton|Thevenin]] values), with feedback resistor $R_f$ from the output. Assuming a push-pull output swinging $V_{OL}$ to $V_{OH}$:

$$V_+ = \frac{V_{ref}R_f + V_{out}R_{th}}{R_{th}+R_f} \qquad \Delta V = (V_{OH}-V_{OL})\frac{R_{th}}{R_{th}+R_f}$$

Example: 3.3 V supply, 10 kΩ/10 kΩ divider ($V_{ref} = 1.65$ V, $R_{th} = 5$ kΩ), $R_f = 100$ kΩ gives $V_H = 1.729$ V, $V_L = 1.571$ V, $\Delta V = 157$ mV.

## Comparator versus op-amp

Comparators recover quickly from saturation and often have open-drain or open-collector outputs that need a pull-up, which also allows level translation and wired-AND.

## Pitfalls

- Forgetting the pull-up on an open-drain output: the output never goes high. The pull-up also adds to $R_f$ in the high state and shifts $V_H$.
- Using an op-amp as a comparator: slow recovery, unsuitable output levels, and some parts have input protection diodes that conduct with large differential voltage.
- Hysteresis smaller than the peak-to-peak noise.
- Inputs outside the common-mode range.
- Swapping inputs so the feedback is negative and the circuit sits in its linear region or oscillates.
- Debouncing a mechanical switch with hysteresis alone; add an RC filter or debounce in firmware ([[debouncing]]).

Textbook: `tb-5-05-operational-amplifiers`.

## Related

- [[op-amp-basics]]
- [[debouncing]]
- [[rc-circuits-and-time-constants]]
- [[open-drain-vs-push-pull]]
- [[logic-families-and-thresholds]]
- [[snippet-debounce-counter]]

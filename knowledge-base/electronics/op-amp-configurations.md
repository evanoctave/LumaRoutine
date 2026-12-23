---
id: kb-op-amp-configurations
title: "Op-amp circuit configurations"
type: note
domain: electronics
tags: [electronics, analog, opamp, reference]
difficulty: 2
status: draft
prerequisites: [kb-op-amp-basics]
next: [kb-passive-filters, kb-adc-front-ends]
verified: false
updated: 2026-12-23
aliases: [inverting amplifier, non-inverting amplifier, buffer, difference amplifier, transimpedance]
sources: [tb-5-05-operational-amplifiers]
---

# Op-amp circuit configurations

These are the standard negative-feedback circuits built from one operational amplifier (op-amp). All formulas assume an ideal part operating inside its input and output ranges.

## Table

| Circuit | Output | Input resistance |
|---|---|---|
| Follower (buffer) | $V_{in}$ | very high |
| Non-inverting | $V_{in}(1 + R_f/R_g)$ | very high |
| Inverting | $-V_{in}R_f/R_{in}$ | $R_{in}$ |
| Summing (inverting) | $-R_f\sum V_i/R_i$ | $R_i$ per input |
| Difference, matched ratios | $(R_2/R_1)(V_b - V_a)$ | finite, unequal |
| Transimpedance | $-I_{in}R_f$ | near zero |

```
 non-inverting:                 inverting:
 Vin ---(+)\                    GND ---(+)\
           >--+-- Vout                     >--+-- Vout
       +-(-)/ |                     +-(-)/  |
       |      |                     |       |
       +-[Rf]-+          Vin -[Rin]-+-[Rf]--+
       |
      [Rg]
       |
      GND
```

Difference amplifier: $R_1$ from $V_a$ to the inverting input, $R_2$ as feedback, $R_1$ from $V_b$ to the non-inverting input, $R_2$ from there to ground (or to a reference that shifts the output).

A capacitor across $R_f$ limits bandwidth at $f_c = 1/(2\pi R_f C_f)$ and helps stability.

## Pitfalls

- Single supply with an inverting stage and a ground reference: the output would need to go negative and sticks at the rail. Reference the non-inverting input to mid-supply.
- Difference amplifier with loosely matched resistors: common-mode rejection is poor. Use a matched network or an instrumentation amplifier.
- Forgetting that a difference or inverting stage loads the source.
- Very large resistors: bias current, noise and stray capacitance take over. Very small ones overload the output.
- Choosing a part that is not unity-gain stable for a follower.

Textbook: `tb-5-05-operational-amplifiers`.

## Related

- [[op-amp-basics]]
- [[passive-filters]]
- [[adc-front-ends]]
- [[analog-sensor-interfaces]]
- [[voltage-dividers]]
- [[sheet-electronics-formulas]]

---
id: kb-op-amp-basics
title: "Operational amplifier basics"
type: note
domain: electronics
tags: [electronics, analog, opamp]
difficulty: 2
status: draft
prerequisites: [kb-voltage-dividers]
next: [kb-op-amp-configurations, kb-comparators-and-hysteresis]
verified: false
updated: 2026-12-23
aliases: [op-amp, opamp, golden rules, gain-bandwidth product]
sources: [tb-5-05-operational-amplifiers]
---

# Operational amplifier basics

An operational amplifier (op-amp) is a very high gain amplifier of the difference between its two inputs: $V_{out} = A(V_+ - V_-)$. It is normally used with negative feedback (part of the output returned to the inverting input), so the circuit's behaviour is set by external parts rather than by $A$.

## Golden rules (ideal op-amp, negative feedback, output not at a limit)

1. No current flows into either input.
2. The output moves so that $V_+ = V_-$.

## Real limits to check

| Parameter | Effect |
|---|---|
| Input common-mode range | inputs outside it give wrong output |
| Output swing | how close to each rail, under load |
| Input offset voltage | DC error, multiplied by the noise gain |
| Input bias current | error voltage across large resistors |
| Gain-bandwidth product (GBW) | bandwidth $\approx$ GBW / noise gain |
| Slew rate (SR) | maximum output rate of change |

For a sine of peak amplitude $V_{pk}$, avoiding slew distortion needs

$$f_{max} = \frac{SR}{2\pi V_{pk}}$$

Example: a 1 MHz GBW part at noise gain 10 has about 100 kHz bandwidth. At 0.5 V/µs and 1 V peak, slew limiting starts near 80 kHz. Noise gain is $1 + R_f/R_g$, also for the inverting amplifier.

## Pitfalls

- Assuming any op-amp works from 3.3 V single supply. Many need headroom at inputs or output; look for rail-to-rail input and output specifications and read what they guarantee.
- Applying the golden rules with no feedback or with positive feedback.
- Expecting a single-supply circuit to output negative voltages; bias signals to mid-supply.
- Driving a large capacitance directly, causing oscillation; isolate with a series resistor.
- Omitting the [[decoupling-capacitors|decoupling capacitor]] at the supply pin.
- Leaving unused channels floating; wire each as a follower with its input tied within range.

Textbook: `tb-5-05-operational-amplifiers`.

## Related

- [[op-amp-configurations]]
- [[comparators-and-hysteresis]]
- [[analog-sensor-interfaces]]
- [[adc-front-ends]]
- [[decoupling-capacitors]]
- [[bode-plots]]

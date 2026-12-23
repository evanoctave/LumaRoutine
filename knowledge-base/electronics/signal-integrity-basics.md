---
id: kb-signal-integrity-basics
title: Signal Integrity Basics
type: note
domain: electronics
tags: [signal-integrity, edges, crosstalk]
difficulty: 3
status: draft
prerequisites: []
next: [kb-transmission-lines-and-termination]
verified: false
updated: 2026-12-23
aliases: [SI basics]
sources: [tb-5-09-signal-integrity]
---

# Signal Integrity Basics

Signal integrity (SI) is whether a digital signal arrives at the receiver as a clean, correctly timed transition. The wire is not ideal: it has resistance, inductance and capacitance, so edges ring, slow down, couple into neighbours and reflect. What decides how much this matters is the **edge rate** (rise/fall time $t_r$), not the clock frequency: a 1 Hz signal with a 1 ns edge has 1 ns edge problems.

## Essentials

| Quantity | Relation |
|---|---|
| Bandwidth of an edge (10-90 %, first-order estimate) | $BW \approx 0.35 / t_r$ |
| Voltage across an inductance | $v = L\,\dfrac{di}{dt}$ |
| Current into a capacitance | $i = C\,\dfrac{dv}{dt}$ |

Example: 20 mA switching in 1 ns through 10 nH of ground lead or package inductance gives $10^{-8} \times 0.02 / 10^{-9} = 0.2$ V of bounce.

| Symptom | Usual cause | First remedy |
|---|---|---|
| Overshoot and ringing | Unterminated line or long return loop | Series resistor at the driver; shorten the path |
| Slow, rounded edge | Capacitive load, weak pull-up | Lower load, stronger drive or smaller pull-up |
| Glitch on a quiet net | Crosstalk from a parallel aggressor | More spacing, solid reference plane underneath |
| Ground bounce | Many outputs switching through shared inductance | Decoupling, more ground pins and vias |
| Double clocking | Non-monotonic edge crossing the threshold twice | Termination; Schmitt-trigger input |

On a microcontroller, the general-purpose input/output (GPIO) output speed setting controls edge rate. Choose the slowest setting that meets timing.

## Pitfalls

- Judging by clock frequency and ignoring the edge.
- Setting every GPIO to the fastest speed "to be safe", which adds ringing and emissions.
- Blaming the signal for what the probe's long ground clip added. See [[oscilloscope-basics]].
- Lowering the SPI (Serial Peripheral Interface) clock and expecting reflections to vanish: the edges are unchanged; there is only more time to settle before sampling.

## Related

- [[transmission-lines-and-termination]]
- [[grounding-and-return-paths]]
- [[emi-basics]]
- [[decoupling-capacitors]]
- [[logic-families-and-thresholds]]
- [[gpio-modes]]

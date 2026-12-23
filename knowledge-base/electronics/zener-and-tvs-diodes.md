---
id: kb-zener-and-tvs-diodes
title: "Zener and TVS diodes"
type: note
domain: electronics
tags: [electronics, semiconductors, protection, esd]
difficulty: 2
status: draft
prerequisites: [kb-diodes]
next: [kb-esd-protection]
verified: false
updated: 2026-12-23
aliases: [Zener, transient voltage suppressor, clamp diode]
sources: [tb-5-03-diodes-and-bjts, tb-5-06-power-regulation]
---

# Zener and TVS diodes

Both are diodes meant to conduct in reverse breakdown. A Zener diode holds a roughly constant voltage at small, steady currents (references and gentle clamps). A transient voltage suppressor (TVS) diode absorbs short, large pulses such as electrostatic discharge (ESD) or inductive surges.

## Zener shunt regulator

```
 Vin --[ Rs ]--+---- Vz (to load)
               |
              zener (cathode up)
               |
              GND
```

$$R_s = \frac{V_{in} - V_Z}{I_Z + I_L}$$

Size $R_s$ so the Zener keeps its minimum current at minimum input and maximum load, then check dissipation at maximum input and no load: $P_Z = V_Z I_{Z,max}$.

Example: 12 V in, 5.1 V Zener, 5 mA load, 5 mA Zener current gives $R_s = 690$ Ω (use 680 Ω). With the load removed the Zener takes about 10.1 mA, 52 mW.

## TVS selection parameters

| Parameter | Requirement |
|---|---|
| Stand-off (working) voltage | at or above the normal signal or rail maximum |
| Breakdown voltage | where conduction starts |
| Clamping voltage at peak pulse current | below what the protected part survives |
| Capacitance | low enough for the signal speed |
| Peak pulse power or current | for the stated pulse shape |

Place a TVS at the connector, with a very short, wide path to ground; series inductance adds voltage during a fast pulse.

## Pitfalls

- Expecting the clamping voltage to equal the stand-off voltage. It is considerably higher under surge current.
- Low-voltage Zeners (below about 5 V) have a soft knee and leak noticeably below their nominal voltage.
- Using a Zener regulator for a variable or large load; use a [[linear-voltage-regulators|regulator]].
- Using a high-capacitance TVS on a fast data line, which degrades the signal.
- Continuous overvoltage on a TVS: it is rated for pulses and will overheat, often failing short.

Textbook: `tb-5-03-diodes-and-bjts`, `tb-5-06-power-regulation`.

## Related

- [[diodes]]
- [[esd-protection]]
- [[reverse-polarity-protection]]
- [[linear-voltage-regulators]]
- [[flyback-diodes-and-inductive-loads]]

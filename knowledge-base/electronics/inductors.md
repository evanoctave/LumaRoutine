---
id: kb-inductors
title: "Inductors"
type: note
domain: electronics
tags: [electronics, components, passives, power]
difficulty: 2
status: draft
prerequisites: [kb-ohms-law-and-power]
next: [kb-rl-and-rlc-circuits, kb-switching-regulators]
verified: false
updated: 2026-12-23
aliases: [inductor, coil, ferrite bead]
sources: [tb-5-02-transient-and-ac-analysis, tb-5-06-power-regulation]
---

# Inductors

An inductor stores energy in a magnetic field and opposes changes in current. It is nearly a short circuit for steady direct current and an increasing impedance as frequency rises. Switching regulators, motors, relays and filters all depend on this.

## Formulas

$$v = L\frac{di}{dt} \qquad E = \tfrac12 LI^2$$

With a constant voltage across it, current ramps linearly: $\Delta I = V\,\Delta t / L$. Example: 3 V across 10 µH for 1 µs raises the current by 0.3 A.

Series inductances add; parallel inductances combine as reciprocals (assuming no magnetic coupling).

## Datasheet parameters

| Parameter | Meaning |
|---|---|
| Inductance and tolerance | at a stated test frequency |
| Saturation current $I_{sat}$ | current at which L has fallen by a stated percentage |
| RMS current | current that causes a stated temperature rise |
| DC resistance (DCR) | copper loss $I^2 R$ |
| Self-resonant frequency | above it the part acts capacitive |

The peak current, average plus half the ripple, must stay below $I_{sat}$; the RMS current must stay below the thermal rating. Check both.

A ferrite bead is a different tool: lossy at high frequency and specified as impedance (for example ohms at 100 MHz), used to absorb noise, not to store energy.

## Pitfalls

- Ignoring saturation. L drops, current ramps much faster, and the switch or inductor overheats.
- Choosing $I_{sat}$ from average load current only.
- Interrupting inductor current with no path for it. The voltage rises until something breaks down; see [[flyback-diodes-and-inductive-loads]].
- Placing a ferrite bead in a supply with a low-ESR capacitor and no damping: the pair can resonate, and DC current reduces the bead's impedance.
- Using unshielded inductors next to high-impedance analog nodes; magnetic coupling adds noise ([[emi-basics]]).

Textbook: `tb-5-02-transient-and-ac-analysis`, `tb-5-06-power-regulation`.

## Related

- [[rl-and-rlc-circuits]]
- [[switching-regulators]]
- [[flyback-diodes-and-inductive-loads]]
- [[impedance-and-reactance]]
- [[dc-motor-model]]
- [[emi-basics]]

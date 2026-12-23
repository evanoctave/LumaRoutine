---
id: kb-emi-basics
title: Electromagnetic Interference Basics
type: note
domain: electronics
tags: [emi, emc, noise]
difficulty: 3
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [EMI, EMC]
sources: [tb-5-09-signal-integrity, tb-5-13-pcb-design-with-kicad]
---

# Electromagnetic Interference Basics

Electromagnetic interference (EMI) is unwanted energy that one circuit delivers to another by conduction or by fields. Electromagnetic compatibility (EMC) means your device neither emits too much nor fails when exposed. Every problem has a **source**, a **coupling path** and a **victim**; fixing any one of the three fixes the problem.

## Coupling paths

| Path | Mechanism | Typical fix |
|---|---|---|
| Conducted | Shared supply or ground impedance | Filtering, decoupling, separate return |
| Capacitive (electric field) | $i = C\,dv/dt$ from a fast-voltage node | Distance, shield tied to ground, smaller node |
| Inductive (magnetic field) | $v = M\,di/dt$ between loops | Shrink both loops, twist the pair |
| Radiated | Loops and cables acting as antennas | Smaller loops, slower edges, cable filtering |

## Where the energy is

A trapezoidal clock with pulse width $\tau$ and rise time $t_r$ has a spectral envelope that is flat, then falls 20 dB per decade above $f_1 = 1/(\pi\tau)$, then 40 dB per decade above $f_2 = 1/(\pi t_r)$. For $t_r = 2$ ns, $f_2 \approx 159$ MHz, so even a slow clock with sharp edges has harmonics far up. Slower edges are the cheapest emission fix.

Small-loop differential-mode radiation grows with current, loop area and frequency squared. Common-mode current on an attached cable is often the larger emitter, even though it is small.

Regulatory limits exist for sold products (for example FCC Part 15 in the United States and CISPR 32 for multimedia equipment); a hobby board passing on the bench says nothing about compliance.

## Pitfalls

- Adding ferrite beads blindly: a bead has a frequency-dependent impedance and saturates with direct current.
- Grounding a cable shield through a long "pigtail" wire, whose inductance defeats it.
- Large switch-node copper and loose input-capacitor loop on a buck converter.
- Leaving a motor without suppression next to sensor wires.
- Treating a random reset as a software bug without checking whether it correlates with a relay or motor switching.

## Related

- [[grounding-and-return-paths]]
- [[signal-integrity-basics]]
- [[switching-regulators]]
- [[flyback-diodes-and-inductive-loads]]
- [[esd-protection]]
- [[passive-filters]]
- [[decibels]]

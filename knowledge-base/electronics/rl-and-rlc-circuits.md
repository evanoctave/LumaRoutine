---
id: kb-rl-and-rlc-circuits
title: "RL and RLC circuits"
type: note
domain: electronics
tags: [electronics, transient, resonance]
difficulty: 3
status: draft
prerequisites: [kb-rc-circuits-and-time-constants, kb-inductors]
next: [kb-impedance-and-reactance]
verified: false
updated: 2026-12-23
aliases: [RLC, resonance, damping, ringing]
sources: [tb-5-02-transient-and-ac-analysis]
---

# RL and RLC circuits

A resistor-inductor (RL) circuit is first order: inductor current changes exponentially with $\tau = L/R$. A resistor-inductor-capacitor (RLC) circuit is second order: energy moves back and forth between L and C, so it can overshoot and ring. Every real wire plus capacitance is an unintended RLC circuit.

## Formulas

RL current after applying voltage $V$:

$$i(t) = \frac{V}{R}\left(1 - e^{-tR/L}\right)$$

Series RLC:

$$\omega_0 = \frac{1}{\sqrt{LC}} \qquad f_0 = \frac{1}{2\pi\sqrt{LC}} \qquad \zeta = \frac{R}{2}\sqrt{\frac{C}{L}} \qquad Q = \frac{1}{2\zeta} = \frac{1}{R}\sqrt{\frac{L}{C}}$$

| Damping ratio | Behaviour |
|---|---|
| $\zeta < 1$ | underdamped: overshoot and ringing |
| $\zeta = 1$ | critically damped: fastest response without overshoot |
| $\zeta > 1$ | overdamped: slow, no overshoot |

Parallel RLC has the same $\omega_0$ but $Q = R\sqrt{C/L}$: more resistance means less damping.

## Example

A probe ground lead of 100 nH with 10 pF of capacitance resonates near 159 MHz. The ringing seen on a fast edge may belong to the measurement, not the circuit ([[oscilloscope-basics]]).

A series damping resistor near $2\sqrt{L/C}$ gives $\zeta = 1$; for 10 nH and 10 pF that is about 63 Ω (total, including the driver's output resistance).

## Pitfalls

- Opening an inductive circuit abruptly. $v = L\,di/dt$ produces a large spike that destroys switches; see [[flyback-diodes-and-inductive-loads]].
- Hot-plugging a long cable into a board with low-loss ceramic input capacitors: the LC step can overshoot toward twice the supply voltage.
- Forgetting parasitic resistance, which changes Q greatly, and parasitic inductance, which makes capacitors resonate ([[decoupling-capacitors]]).
- Confusing $\omega$ (radians per second) with $f$ (hertz): a factor of $2\pi$.

Textbook: `tb-5-02-transient-and-ac-analysis`.

## Related

- [[inductors]]
- [[rc-circuits-and-time-constants]]
- [[impedance-and-reactance]]
- [[flyback-diodes-and-inductive-loads]]
- [[signal-integrity-basics]]
- [[oscilloscope-basics]]
- [[transfer-functions]]

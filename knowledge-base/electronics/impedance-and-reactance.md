---
id: kb-impedance-and-reactance
title: "Impedance and reactance"
type: note
domain: electronics
tags: [electronics, ac, analysis]
difficulty: 3
status: draft
prerequisites: [kb-capacitors, kb-inductors]
next: [kb-passive-filters, kb-rl-and-rlc-circuits]
verified: false
updated: 2026-12-23
aliases: [impedance, reactance, phasor impedance]
sources: [tb-5-02-transient-and-ac-analysis]
---

# Impedance and reactance

Impedance $Z$ (ohms) is the ratio of voltage to current for sinusoidal signals, including both amplitude and phase. It is a complex number: the real part is resistance, the imaginary part is reactance $X$. It lets Ohm's and Kirchhoff's laws work for alternating current (AC).

## Formulas

With $\omega = 2\pi f$ and $j^2 = -1$:

$$Z_R = R \qquad Z_C = \frac{1}{j\omega C} \qquad Z_L = j\omega L$$

$$X_C = -\frac{1}{\omega C} \qquad X_L = \omega L \qquad |Z| = \sqrt{R^2 + X^2} \qquad \theta = \arctan\frac{X}{R}$$

Impedances combine in series and parallel like resistances. In a capacitor current leads voltage by 90°; in an inductor it lags by 90°.

| Part | 1 kHz | 1 MHz |
|---|---|---|
| 100 nF capacitor | 1.59 kΩ | 1.59 Ω |
| 10 µH inductor | 62.8 mΩ | 62.8 Ω |

These are ideal magnitudes; real parts add series resistance and parasitics.

## Uses

- A divider of impedances gives a filter's frequency response.
- A voltmeter or probe loads a circuit with its input impedance, which falls with frequency ([[oscilloscope-basics]]).
- Characteristic impedance of a cable or trace is a related but different idea ([[transmission-lines-and-termination]]).

## Pitfalls

- Adding magnitudes: 1 kΩ in series with 1 kΩ of capacitive reactance is 1.41 kΩ, not 2 kΩ.
- Using $f$ where $\omega$ is required (error of $2\pi$).
- Applying a single-frequency impedance to a square wave without considering its harmonics.
- Assuming a multimeter's resistance range measures impedance; it measures DC resistance.
- Forgetting that a capacitor's impedance rises again above self-resonance.

Textbook: `tb-5-02-transient-and-ac-analysis`.

## Related

- [[complex-numbers-and-phasors]]
- [[passive-filters]]
- [[capacitors]]
- [[inductors]]
- [[rl-and-rlc-circuits]]
- [[transfer-functions]]
- [[transmission-lines-and-termination]]

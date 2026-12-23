---
id: kb-thevenin-and-norton
title: "Thevenin and Norton equivalents"
type: note
domain: electronics
tags: [electronics, dc, analysis]
difficulty: 2
status: draft
prerequisites: [kb-kirchhoffs-laws]
next: [kb-rc-circuits-and-time-constants]
verified: false
updated: 2026-12-23
aliases: [Thevenin equivalent, Norton equivalent, source impedance, output resistance]
sources: [tb-5-01-circuit-analysis-dc]
---

# Thevenin and Norton equivalents

Any network of linear sources and resistors, seen from two terminals, behaves exactly like one voltage source in series with one resistor (Thevenin form) or one current source in parallel with that resistor (Norton form). It answers "what happens when I connect a load here?" without re-solving the whole circuit.

## Formulas

$$V_{th} = V_{open\ circuit} \qquad R_{th} = \frac{V_{th}}{I_{short\ circuit}} \qquad I_N = \frac{V_{th}}{R_{th}}$$

With a load $R_L$:

$$V_L = V_{th}\frac{R_L}{R_{th}+R_L}$$

To find $R_{th}$ on paper, replace independent voltage sources with shorts and current sources with opens, then reduce the resistors. Dependent sources stay.

## Measuring output resistance on the bench

1. Measure the open-circuit voltage $V_0$.
2. Attach a known load $R_L$ that the source can safely drive and measure $V_L$.
3. $R_{th} = R_L (V_0 - V_L)/V_L$.

Example: 3.30 V open, 3.00 V with 100 Ω gives $R_{th} = 10$ Ω.

## Where it shows up

| Circuit | Thevenin view |
|---|---|
| Divider $R_1$, $R_2$ | $V_{in}R_2/(R_1+R_2)$ behind $R_1 \parallel R_2$ |
| Battery | open-circuit voltage behind internal resistance |
| GPIO output | rail voltage behind tens of ohms (device-specific; datasheet output levels) |
| RC filter fed by a divider | time constant uses $R_{th}$, not $R_2$ |

Maximum power reaches the load when $R_L = R_{th}$, but efficiency is then only 50 %, so power circuits do not operate there.

## Pitfalls

- Shorting a real supply or battery to "measure" short-circuit current. Use the two-load method.
- Applying it to non-linear circuits (diodes, regulators in current limit) outside a small region around one operating point.
- Assuming the equivalent predicts internal dissipation: it matches only terminal behaviour.
- Confusing this low-frequency resistance with impedance, which varies with frequency ([[impedance-and-reactance]]).

Textbook: `tb-5-01-circuit-analysis-dc`.

## Related

- [[kirchhoffs-laws]]
- [[voltage-dividers]]
- [[impedance-and-reactance]]
- [[rc-circuits-and-time-constants]]
- [[battery-basics]]
- [[adc-front-ends]]

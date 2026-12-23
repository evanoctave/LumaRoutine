---
id: kb-rc-circuits-and-time-constants
title: "RC circuits and time constants"
type: note
domain: electronics
tags: [electronics, transient, timing]
difficulty: 2
status: draft
prerequisites: [kb-voltage-dividers, kb-capacitors]
next: [kb-passive-filters, kb-rl-and-rlc-circuits]
verified: false
updated: 2026-12-23
aliases: [RC time constant, tau, RC delay]
sources: [tb-5-02-transient-and-ac-analysis]
---

# RC circuits and time constants

A resistor-capacitor (RC) circuit cannot change its capacitor voltage instantly: after a step it approaches the new value exponentially with time constant $\tau = RC$ (seconds, when R is in ohms and C in farads). This sets reset delays, debounce filters, bus rise times and filter cutoffs.

## Formulas

General first-order step response:

$$v(t) = V_{final} + (V_{initial} - V_{final})\,e^{-t/\tau}$$

Time to reach a voltage $v$ when charging from 0 toward $V$:

$$t = -RC\ln\left(1 - \frac{v}{V}\right)$$

| Time | Charge progress |
|---|---|
| $0.69\tau$ | 50 % |
| $1\tau$ | 63.2 % |
| $3\tau$ | 95.0 % |
| $5\tau$ | 99.3 % |

10 % to 90 % rise time is $2.2\tau$.

```
 V |          .-------  final
   |      .-'
   |    /      63% at t = tau
   |  /
   | /
   +-----+-------------- t
        tau
```

10 kΩ with 100 nF gives $\tau = 1$ ms. To settle an N-bit ADC input to within half a least significant bit after a full-scale step needs $t \ge \tau \ln(2^{N+1})$, which is $9.0\tau$ for 12 bits.

## Pitfalls

- Treating $5\tau$ as "settled" for precision work: 99.3 % is about 28 counts short on a 12-bit full-scale step.
- Forgetting other resistance and capacitance. Use the [[thevenin-and-norton|Thevenin]] resistance seen by the capacitor, including source and load.
- Feeding a slow RC edge into a plain digital input. It dwells near the threshold and can toggle repeatedly; use a Schmitt-trigger input ([[comparators-and-hysteresis]]).
- Using RC delays as precise timers. Capacitor tolerance, temperature and bias voltage move $\tau$ widely; use a [[timers-and-counters|hardware timer]].
- Discharging a large capacitor straight into a pin or switch with no series resistance.
- Ignoring the capacitor's charge when power is cycled quickly: a reset circuit may not restart from zero.

Textbook: `tb-5-02-transient-and-ac-analysis`.

## Related

- [[capacitors]]
- [[passive-filters]]
- [[debouncing]]
- [[comparators-and-hysteresis]]
- [[i2c-addressing-and-pullups]]
- [[adc-front-ends]]
- [[rl-and-rlc-circuits]]

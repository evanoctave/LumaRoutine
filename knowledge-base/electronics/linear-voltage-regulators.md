---
id: kb-linear-voltage-regulators
title: Linear voltage regulators
type: note
domain: electronics
tags: [power, regulator, ldo, thermal]
difficulty: 2
status: draft
prerequisites: [kb-ohms-law-and-power]
next: [kb-switching-regulators]
verified: false
updated: 2026-12-23
aliases: [LDO, low-dropout regulator]
sources: [tb-5-06-power-regulation]
---

# Linear voltage regulators

A linear regulator holds a constant output voltage by acting as an automatically adjusted resistance in series with the load: the difference between input and output voltage is burned off as heat. It is quiet, cheap and needs few parts, but it can only step **down**. A low-dropout (LDO) regulator is one that keeps regulating with a small input-to-output difference, called the dropout voltage.

## Essentials

$$P_D = (V_{IN}-V_{OUT})\,I_{LOAD} + V_{IN}\,I_Q \qquad T_J = T_A + P_D\,\theta_{JA}$$

$I_Q$ is the quiescent current (what the regulator itself draws), $T_J$ the junction temperature, $T_A$ the ambient temperature and $\theta_{JA}$ the junction-to-ambient thermal resistance from the datasheet. Efficiency can never exceed $V_{OUT}/V_{IN}$.

Illustrative case: 5 V to 3.3 V at 300 mA gives $P_D = 1.7 \times 0.3 = 0.51$ W (ignoring $I_Q$). With an assumed $\theta_{JA}$ of 100 °C/W the junction sits 51 °C above ambient. The same load from 12 V dissipates 2.61 W, a 261 °C rise: not workable.

```
VIN ---+---[ IN   OUT ]---+--- VOUT
       |       GND        |
      CIN       |        COUT
       |        |         |
GND ---+--------+---------+
```

| Datasheet line | Why it matters |
|---|---|
| Dropout voltage at your load current | sets the minimum $V_{IN}$ |
| Output capacitor: value and ESR range | stability of the control loop |
| $I_Q$ | dominates battery life in sleep |
| Power-supply rejection ratio (PSRR) versus frequency | how much input ripple gets through |

ESR means equivalent series resistance, the parasitic resistance of a capacitor.

## Pitfalls

- Checking only the current rating. A "1 A" part may overheat at a few hundred milliamps with a large voltage drop in a small package.
- Fitting any output capacitor. Some LDOs need a minimum ESR, others are specified for ceramics; the wrong one oscillates.
- Forgetting that ceramic capacitors lose capacitance under direct-current bias.
- Using the typical dropout at light load instead of the maximum at your current and temperature.
- Back-feeding the output (for example from a programmer) when the input is off; check whether the part tolerates reverse current.

## Related

- [[switching-regulators]]
- [[power-budgeting]]
- [[decoupling-capacitors]]
- [[reading-datasheets]]
- [[procedure-debug-power-rail]]
- [[margin-and-derating]]

---
id: kb-capacitors
title: "Capacitors"
type: note
domain: electronics
tags: [electronics, components, passives]
difficulty: 1
status: draft
prerequisites: [kb-ohms-law-and-power]
next: [kb-rc-circuits-and-time-constants, kb-decoupling-capacitors]
verified: false
updated: 2026-12-23
aliases: [capacitor types, MLCC, electrolytic, ESR]
sources: [tb-5-02-transient-and-ac-analysis, tb-5-12-schematics-datasheets-component-selection]
---

# Capacitors

A capacitor stores charge and energy in an electric field, and opposes changes in voltage. It passes alternating current more easily as frequency rises and blocks steady direct current (apart from leakage).

## Formulas

$$Q = CV \qquad i = C\frac{dv}{dt} \qquad E = \tfrac12 CV^2$$

Parallel capacitances add; series capacitances combine as $1/C = 1/C_1 + 1/C_2$.

## Types

| Type | Strength | Watch for |
|---|---|---|
| Multilayer ceramic (MLCC), C0G/NP0 | stable, low loss | small values only |
| MLCC, X7R or X5R | much capacitance per volume | loses capacitance under DC bias and temperature; microphonic |
| Aluminium electrolytic | cheap bulk | polarised, higher series resistance, dries out with heat |
| Tantalum | compact bulk | polarised, can fail short and burn on surges |
| Film | low loss, stable | physically large |

X7R is rated -55 to +125 °C and X5R -55 to +85 °C, each within ±15 % over temperature. That figure does not include DC-bias loss or initial tolerance.

Real capacitors have equivalent series resistance (ESR) and equivalent series inductance (ESL). Above the self-resonant frequency the part behaves as an inductor.

Ceramic code: three digits are two digits and a power of ten in picofarads, so 104 = 100 000 pF = 100 nF.

## Pitfalls

- Assuming a 10 µF ceramic is 10 µF in circuit. A small package near its rated voltage can lose more than half; check the maker's DC-bias curve.
- Voltage rating with no margin, especially where inductive spikes or hot-plug overshoot occur.
- Reversing a polarised part.
- Putting a very low-ESR ceramic on a regulator that needs some ESR for stability; follow the regulator datasheet ([[linear-voltage-regulators]]).
- Touching large charged capacitors: they hold energy after power-off.
- Using X7R where value accuracy matters (timing, filters, crystal load); use C0G ([[crystal-oscillators]]).

Textbook: `tb-5-02-transient-and-ac-analysis`, `tb-5-12-schematics-datasheets-component-selection`.

## Related

- [[rc-circuits-and-time-constants]]
- [[decoupling-capacitors]]
- [[impedance-and-reactance]]
- [[passive-filters]]
- [[inductors]]
- [[margin-and-derating]]
- [[reading-datasheets]]

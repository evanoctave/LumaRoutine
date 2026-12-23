---
id: kb-resistors-and-tolerances
title: "Resistors, tolerances and standard values"
type: note
domain: electronics
tags: [electronics, components, passives, tolerance]
difficulty: 1
status: draft
prerequisites: [kb-ohms-law-and-power]
next: [kb-voltage-dividers]
verified: false
updated: 2026-12-23
aliases: [E-series, E24, E96, resistor values]
sources: [tb-5-01-circuit-analysis-dc, tb-5-12-schematics-datasheets-component-selection]
---

# Resistors, tolerances and standard values

A resistor is specified by more than its resistance: tolerance, power rating, temperature coefficient and voltage rating decide whether it works in the circuit. Values come from standard preferred-number series (E-series), so you design with what exists.

## Series and tolerance

| Series | Values per decade | Usual tolerance |
|---|---|---|
| E12 | 12 | 10 % |
| E24 | 24 | 5 % (1 % also sold) |
| E96 | 96 | 1 % |

E12: 10 12 15 18 22 27 33 39 47 56 68 82.

E24 adds: 11 13 16 20 24 30 36 43 51 62 75 91.

## Surface-mount codes

- Three digits `472`: 47 × 10² = 4.7 kΩ.
- Four digits `4701`: 470 × 10¹ = 4.70 kΩ.
- `4R7`: 4.7 Ω. `0`: a jumper.

Colour bands: [[sheet-resistor-colour-codes-and-e-series]].

## Error budget

$$R = R_{nom}\,(1 \pm tol)\,(1 + TCR \cdot \Delta T)$$

TCR is the temperature coefficient of resistance, usually in parts per million per kelvin (ppm/K). A 100 ppm/K part moves 0.4 % over a 40 K change. Add initial tolerance, temperature drift and ageing for a worst case.

## Pitfalls

- Exceeding the power rating. Small chip resistors are rated a fraction of a watt, less at high ambient temperature; read the derating curve.
- Exceeding the maximum working voltage on small high-value parts, even though the power is tiny.
- Specifying a non-existent value such as 25 kΩ; pick the nearest E-series value and recompute the result.
- Buying 1 % parts for a pull-up (pointless) or using 5 % parts in a measurement divider (harmful).
- Measuring a resistor in circuit: parallel paths lower the reading ([[multimeter-usage]]).

Textbook: `tb-5-01-circuit-analysis-dc`, `tb-5-12-schematics-datasheets-component-selection`.

## Related

- [[voltage-dividers]]
- [[ohms-law-and-power]]
- [[sheet-resistor-colour-codes-and-e-series]]
- [[error-propagation-and-tolerances]]
- [[margin-and-derating]]
- [[multimeter-usage]]

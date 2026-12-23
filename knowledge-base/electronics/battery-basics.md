---
id: kb-battery-basics
title: Battery basics
type: note
domain: electronics
tags: [power, battery, li-ion]
difficulty: 2
status: draft
prerequisites: [kb-ohms-law-and-power]
next: [kb-power-budgeting]
verified: false
updated: 2026-12-23
aliases: [cells, Li-ion, C-rate]
sources: [tb-5-06-power-regulation, tb-4-25-low-power-design]
---

# Battery basics

A battery is one or more electrochemical cells that behave, to a first approximation, like a voltage source in series with an internal resistance. Capacity is quoted in ampere-hours (Ah) under specific test conditions, voltage sags under load and falls as the cell empties, and rechargeable lithium cells are a safety hazard if abused.

## Essentials

$$V_{terminal} = V_{OC} - I\,R_{int} \qquad \text{energy (Wh)} \approx \text{Ah} \times V_{nominal}$$

$V_{OC}$ is the open-circuit voltage. The **C-rate** is current relative to capacity: 1C for a 2000 mAh cell is 2 A, 0.5C is 1 A.

| Chemistry | Nominal cell voltage | Rechargeable | Note |
|---|---|---|---|
| Alkaline | 1.5 V | no | voltage slopes down steadily |
| NiMH (nickel-metal hydride) | 1.2 V | yes | flat discharge |
| Li-ion / Li-polymer | 3.6 to 3.7 V | yes | usually charged to 4.2 V; cutoff per datasheet |
| LiFePO4 (lithium iron phosphate) | 3.2 to 3.3 V | yes | very flat curve |
| Lithium coin (CR2032) | 3 V | no | high internal resistance, weak at pulses |

Cells in series add voltage; in parallel add capacity and current capability.

Sag example: 100 mA through an assumed 20 Ω of internal resistance drops 2 V, which resets a microcontroller running from a coin cell.

## Pitfalls

- Charging lithium cells without a charger IC that does constant-current then constant-voltage (CC/CV) with the right limit for that chemistry.
- Using a bare lithium cell with no protection against over-discharge, over-charge and short circuit.
- Charging Li-ion below 0 °C, or using a swollen or punctured cell.
- Estimating state of charge from voltage under load, or on a flat-curve chemistry such as LiFePO4.
- Reading the battery through a permanently connected divider that drains it.
- Putting mismatched or differently charged cells in series or parallel.

## Related

- [[power-budgeting]]
- [[voltage-dividers]]
- [[reverse-polarity-protection]]
- [[brown-out-detection]]
- [[linear-voltage-regulators]]
- [[switching-regulators]]

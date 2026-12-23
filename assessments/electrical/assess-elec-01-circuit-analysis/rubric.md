---
id: assess-elec-01-rubric
title: "Electrical 1 method rubric"
type: assessment
domain: electronics
tags: [assessment, rubric]
difficulty: 3
status: draft
prerequisites: []
next: []
verified: "not calibrated against test takers"
updated: 2026-12-23
---

# Electrical 1 method rubric (100 points, written part = 40 % of the total)

The quiz already grades final numbers. These points are for work a reviewer could follow.
Per calculation item: full = equation, substitution, unit and a correct method; half = right
method with an algebra/arithmetic slip, or missing units; zero = no visible method, even if the
number is right. A wrong value carried forward correctly loses no further method points.

| Problem | Points | What earns them |
|---|---|---|
| 1 | 16 | Two KCL equations with a stated sign convention (8); solution and source power (4); (d) direction from V_B > V_A (4) |
| 2 | 14 | Open-circuit voltage (3); source deactivation for R_th (3); load current and max power (4); (d) names efficiency or signal/voltage transfer as the real goal in an example (4) |
| 3 | 16 | Parallel combination (5); error computed against the unloaded value (3); currents (2); (d) a workable fix with its cost: buffer amplifier, switched divider, or capacitor at the node for slow sampling (6) |
| 4 | 16 | Charging and discharging exponentials (8); current and energy (2); (e) capacitor does not discharge far enough in the dip, mentions supervisor or diode (6) |
| 5 | 12 | Transfer function written (4); dB and phase (3); (d) passband gain 10/11.6 = 0.862 and cutoff from C with R parallel load, about 1.15 kHz (5) |
| 6 | 13 | LED (3); gain and clipping (6); bandwidth with its "single dominant pole" assumption (4) |
| 7 | 13 | Currents and resistor (6); (e) flyback diode across the coil, cathode to 5 V, explains inductive voltage (5); notes GPIO current limit must be checked in the datasheet (2) |

Score = points earned. Enter it honestly; in `eng` it is stored as self-scored.

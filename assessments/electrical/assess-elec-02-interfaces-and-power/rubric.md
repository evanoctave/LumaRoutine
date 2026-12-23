---
id: assess-elec-02-rubric
title: "Electrical 2 method and judgement rubric"
type: assessment
domain: electronics
tags: [assessment, rubric]
difficulty: 4
status: draft
prerequisites: []
next: []
verified: "not calibrated against test takers"
updated: 2026-12-23
---

# Electrical 2 rubric (100 points, written part = 40 % of the total)

Numbers are graded by the quiz. Score method and engineering judgement here. Half credit for a
right idea with a gap in the argument; none for a bare assertion.

| Problem | Points | Required for full marks |
|---|---|---|
| 1 | 16 | Both bounds derived, including 0.8473 (8); verdict (2); two of: less capacitance (shorter wires, fewer devices), slower bus mode, bus buffer or segmentation, active pull-up (6) |
| 2 | 16 | Divider arithmetic (6); byte framing (2); sampling budget: last sample 9.5 bit times after the start edge, must err by less than half a bit, 5.3 % total; 2 % + 3.55 % = 5.55 % exceeds it (8) |
| 3 | 15 | Thevenin resistance used for timing (6); (c) compares 3.84 us with a 0.5 us half period (3); (d) 3.3 V < 3.5 V, not guaranteed, names a fix (3); (e) open-drain bidirectional line: divider loads and attenuates the low-voltage side's drive, use a bidirectional MOSFET shifter or translator (3) |
| 4 | 15 | Thermal chain (7); (d) about 2.2 W and a junction far above the limit, so shutdown or damage (4); buck with its ripple and layout cost (4) |
| 5 | 14 | Weighted average (5); (c) computes both (5); (d) two of self-discharge, temperature, peak current and cell internal resistance, ageing, wake-up energy, dropout voltage (4) |
| 6 | 12 | ESR split (5); derating to 250 uF nominal or more (4); (c) low-inductance path for fast edges, placed at the pin (3) |
| 7 | 12 | Energy (2); exponential with the diode drop (5); (c) breakdown or parasitic capacitance; diode slows release, zener or resistor in series with the diode speeds it at higher switch voltage (5) |

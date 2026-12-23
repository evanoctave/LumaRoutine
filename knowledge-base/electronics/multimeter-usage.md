---
id: kb-multimeter-usage
title: Multimeter Usage
type: note
domain: electronics
tags: [multimeter, measurement, safety]
difficulty: 1
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [DMM, digital multimeter]
sources: [tb-5-14-test-equipment-oscilloscopes-logic-analyzers]
---

# Multimeter Usage

A digital multimeter (DMM) measures voltage, current, resistance and continuity as one slowly updated number. The connection differs by quantity, and using the wrong one is how meters and boards get damaged.

## Connections

| Measure | Connect | Power | Jacks |
|---|---|---|---|
| Voltage | In **parallel** | On | COM and V |
| Current | In **series** (break the circuit) | On | COM and mA or A |
| Resistance, continuity, diode | Across the part | **Off**, capacitors discharged | COM and V/ohm |

## Loading and burden

Voltage mode has a finite input resistance, commonly 10 Mohm. Measuring the midpoint of two 1 Mohm resistors on 3.3 V puts the meter across the lower one: $1\,\text{M} \parallel 10\,\text{M} = 909$ kohm, so it reads $3.3 \times 909/1909 = 1.57$ V instead of 1.65 V.

Current mode inserts a shunt; the voltage it drops (burden voltage) can brown out a low-voltage board, especially on the sensitive ranges.

## Good habits

- Test the meter on a known source before trusting a "0 V".
- Start on a high range if not auto-ranging.
- For small resistances, short the leads and subtract that reading.
- Move the red lead back to V immediately after measuring current.
- Mains work needs a meter and leads with a suitable category rating (CAT II, III, IV) and training.

## Pitfalls

- Measuring "voltage" with the lead still in the current jack: a near short across the supply.
- Measuring resistance in circuit and reading parallel paths.
- Reading a pulse-width-modulated (PWM) pin on DC volts and treating the average as the level.
- Continuity beep on a rail with large capacitors: a brief beep while charging is not a short.
- Expecting to see millisecond dips or current spikes; use an oscilloscope.

## Related

- [[ohms-law-and-power]]
- [[voltage-dividers]]
- [[oscilloscope-basics]]
- [[bench-power-supply-usage]]
- [[procedure-debug-power-rail]]

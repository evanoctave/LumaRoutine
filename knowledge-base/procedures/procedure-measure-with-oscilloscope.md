---
id: kb-procedure-measure-with-oscilloscope
title: "Procedure: take a measurement with an oscilloscope"
type: procedure
domain: electronics
tags: [procedure, oscilloscope, measurement, bench]
difficulty: 2
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [scope measurement]
sources: [tb-5-14-test-equipment-oscilloscopes-logic-analyzers, tb-5-09-signal-integrity]
---

# Procedure: take a measurement with an oscilloscope

## When to use
You need voltage versus time: levels, edges, ripple, timing, glitches.

## What you need
Oscilloscope, passive 10x probe with ground spring or short clip, the expected signal (write it down first).

Safety: the ground clip of a bench scope is normally connected to protective earth. Clip it only to circuit ground; clipping it elsewhere shorts that node. Never probe mains or mains-connected circuits.

## Decision path
```mermaid
flowchart TD
  A["Need a waveform"] --> B["Predict levels and timing"]
  B --> C["Compensate probe, set ratio"]
  C --> D{"Stable display?"}
  D -->|no| E["Fix trigger source, level, mode"]
  D -->|yes| F{"Ringing or noise plausible?"}
  F -->|doubtful| G["Shorten ground, recheck"]
  F -->|yes| H["Measure and record"]
  E --> D
```

## Steps
1. **Predict** amplitude, period and fastest edge. This tells you when the screen is wrong.
2. **Compensate the probe** on the calibration output. Healthy: flat-topped square wave. Overshoot or rounding: turn the trimmer.
3. **Set probe ratio** on the channel to match the probe (10x). Healthy: the 3.3 V rail reads 3.3, not 0.33 or 33.
4. **Ground** at a point next to the signal, using the shortest lead. Long clips form an inductive loop that rings.
5. **Couple and scale:** DC coupling by default; fill most of the vertical range. AC coupling only to view ripple on a rail.
6. **Trigger** on the channel of interest at mid-level, choose edge direction. Use single-shot for one-time events (reset, start-up) and pulse-width or runt triggers for glitches.
7. **Timebase:** show a few periods, then zoom. Check the sample rate stays well above the signal; under-sampling draws a believable, false, slow waveform ([[sampling-and-aliasing]]).
8. **Bandwidth check:** the scope and probe add rise time of roughly $t_r \approx 0.35/BW$. A 100 MHz system shows about 3.5 ns even for an ideal edge.
9. **Measure** with cursors or built-in measurements; note setup with the value (probe, coupling, bandwidth limit). Save a screenshot.
10. **Sanity check** against step 1. If it disagrees, verify the probe on a known source before blaming the circuit.

## Useful setups
| Task | Setup |
|---|---|
| Supply ripple | AC coupling, tip-and-barrel spring, 20 MHz limit |
| Start-up of a rail | single-shot, rising trigger near 10 % |
| Firmware timing | toggle a spare GPIO, measure pulses |
| Serial traffic | trigger on start edge, enable protocol decode if present |

## Common dead ends
- Pressing autoset repeatedly on a rare event.
- Using the scope to count thousands of bytes; use [[logic-analyzer-basics]].

## Pitfalls
- A 1x probe setting loads the node with far more capacitance and can stop a crystal oscillator. Even 10x can disturb one; probe a buffered clock output.
- Exceeding the probe's voltage rating, which falls at high frequency.

## Related
[[oscilloscope-basics]], [[multimeter-usage]], [[grounding-and-return-paths]], [[signal-integrity-basics]], [[statistics-for-measurements]]

---
id: kb-oscilloscope-basics
title: Oscilloscope Basics
type: note
domain: electronics
tags: [oscilloscope, measurement, probing]
difficulty: 2
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [scope]
sources: [tb-5-14-test-equipment-oscilloscopes-logic-analyzers]
---

# Oscilloscope Basics

An oscilloscope plots voltage against time. Use it when the analog shape matters: edges, ringing, noise, ripple, levels. A digital storage oscilloscope samples the input, and a **trigger** decides which moment is shown.

## Controls

| Group | Sets |
|---|---|
| Vertical | Volts/division, offset, coupling (DC shows all; AC blocks the average), probe factor |
| Horizontal | Time/division, position; with memory depth this fixes the sample rate |
| Trigger | Source, edge and level; **auto** free-runs, **normal** waits, **single** captures once |

## Numbers

- Rise time of a scope: $t_{scope} \approx 0.35/BW$, so 100 MHz gives 3.5 ns.
- Measured edge: $t_{meas} \approx \sqrt{t_{sig}^2 + t_{scope}^2}$. A 2 ns edge on that scope reads about 4.0 ns.
- Capture length = memory depth / sample rate: 1 Mpoint at 1 GSa/s is 1 ms.
- Ground-lead ringing: $f \approx 1/(2\pi\sqrt{LC})$. About 150 nH of clip lead with 10 pF rings near 130 MHz; a 10 nH ground spring moves it near 500 MHz.

## Probes

| Setting | Loading (typical) | Use |
|---|---|---|
| 10x | 10 Mohm, about 10-15 pF | Default |
| 1x | 1 Mohm, about 100 pF, bandwidth only a few MHz | Very small slow signals |

Compensate a 10x probe on the calibration output until the square wave has flat tops.

## Pitfalls

- The ground clip is normally tied to mains earth. Clipping it to a non-ground node shorts that node; this can destroy the board or worse on mains circuits.
- Probe factor on the channel not matching the switch on the probe (readings off by 10).
- Aliasing: too slow a time base makes a fast signal look slow. Check with a faster one.
- Using AC coupling and concluding the rail voltage is zero.
- Long ground clip when measuring ripple or edges.

## Related

- [[procedure-measure-with-oscilloscope]]
- [[logic-analyzer-basics]]
- [[signal-integrity-basics]]
- [[sampling-and-aliasing]]
- [[multimeter-usage]]

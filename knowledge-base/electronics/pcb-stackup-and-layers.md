---
id: kb-pcb-stackup-and-layers
title: PCB Stackup and Layers
type: note
domain: pcb
tags: [pcb, stackup, impedance]
difficulty: 3
status: draft
prerequisites: [kb-pcb-layout-basics]
next: []
verified: false
updated: 2026-12-23
aliases: [layer stack]
sources: [tb-5-13-pcb-design-with-kicad, tb-5-09-signal-integrity]
---

# PCB Stackup and Layers

The **stackup** is the ordered list of copper layers and the insulating material between them, with thicknesses. It sets trace impedance, how close each signal is to its return plane, and cost. A core is a cured laminate with copper on both faces; prepreg is the uncured sheet that bonds cores and foils together.

## Common choices

| Layers | Arrangement (top to bottom) | Comment |
|---|---|---|
| 2 | Signal / signal plus ground pour | Keep the bottom as nearly solid ground as possible |
| 4 | Signal / GND / PWR / Signal | Usual default; thin outer dielectric puts signals close to a plane |
| 4 | Signal / GND / GND / Signal | Route power as wide tracks; both outer layers reference ground |

Copper weight 1 oz/ft² is about 35 um thick. A 1 mil is 0.0254 mm. Board thickness of 1.6 mm is common; the individual dielectric heights differ between fabricators, so use their published stackup.

## Microstrip estimate

A microstrip is an outer-layer trace over a plane. One IPC-2141 approximation, reasonable for about $0.1 < w/h < 2$:

$$Z_0 \approx \frac{87}{\sqrt{\varepsilon_r + 1.41}} \ln\!\left(\frac{5.98\,h}{0.8\,w + t}\right)$$

With $h = 0.2$ mm, $w = 0.35$ mm, $t = 0.035$ mm, $\varepsilon_r = 4.3$: $Z_0 \approx 49$ ohm. Treat this as a starting point; use the fabricator's impedance calculator or a field solver for a controlled-impedance order.

## Pitfalls

- A 1.6 mm two-layer board puts the return about 1.5 mm away: a 50 ohm trace would be very wide, so keep fast nets short.
- A signal that changes reference from ground to the power plane needs a nearby capacitor or a different route.
- Splitting the power plane under a fast trace that references it.
- Assuming one value of $\varepsilon_r$: FR-4 (glass-epoxy laminate) varies with resin content and frequency.
- Forgetting to state copper weight and thickness in the fabrication order.

## Related

- [[pcb-layout-basics]]
- [[transmission-lines-and-termination]]
- [[grounding-and-return-paths]]
- [[emi-basics]]
- [[kicad-workflow]]

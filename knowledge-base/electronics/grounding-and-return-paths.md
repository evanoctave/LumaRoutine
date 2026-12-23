---
id: kb-grounding-and-return-paths
title: Grounding and Return Paths
type: note
domain: electronics
tags: [grounding, return-path, ground-plane]
difficulty: 3
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [return current, ground loops]
sources: [tb-5-09-signal-integrity, tb-5-13-pcb-design-with-kicad]
---

# Grounding and Return Paths

Every current flows in a closed loop: whatever leaves a driver must come back. "Ground" is the conductor that carries most of those return currents, and it has resistance and inductance, so two points on it are not at exactly the same voltage. Good grounding means giving each signal a short, continuous return path next to the outgoing one.

## Where the return current goes

| Regime | Return follows | Why |
|---|---|---|
| Direct current and low frequency | Lowest **resistance**, spreading across the plane | $R$ dominates the impedance |
| High frequency and fast edges | Lowest **inductance**, directly under the trace | $\omega L$ dominates; smallest loop area wins |

```text
 good:  signal ==========================>     split plane: signal ========|====>
        plane  <==========================                  return <--+  |  +---
                (mirrors the trace)                                   +-----+  detour = big loop
```

Shared resistance couples circuits. A copper trace 100 mm long, 0.25 mm wide and 35 um thick is about
$R = \rho l/(wt) = 1.68\times10^{-8}\times0.1/(0.25\times10^{-3}\times35\times10^{-6}) \approx 0.19\ \Omega$,
so 1 A of motor current through it shifts the "ground" of everything sharing it by 0.19 V.

## Working rules

- Use one unbroken ground plane; separate noisy and sensitive parts by **placement**, not by cutting the plane.
- Give high-current loads (motors, relays, LED strips) their own path back to the supply.
- When a signal changes layers and reference plane, place a ground via beside the signal via.
- In cables and ribbon connectors, include several ground pins spread among the signals.
- Connect grounds between two boards before expecting single-ended signals to work.

## Pitfalls

- Routing a fast trace across a plane split or a row of anti-pads.
- Splitting analog and digital ground and then routing signals across the gap.
- Assuming the breadboard or jumper-wire ground is 0 V at the far end.
- Creating a ground loop through two mains-earthed instruments, or clipping a scope ground to a live node.
- Using a thin thermal trace as the only ground of a regulator or switching converter.

## Related

- [[signal-integrity-basics]]
- [[emi-basics]]
- [[pcb-layout-basics]]
- [[pcb-stackup-and-layers]]
- [[decoupling-capacitors]]
- [[switching-regulators]]
- [[adc-front-ends]]

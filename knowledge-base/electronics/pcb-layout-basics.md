---
id: kb-pcb-layout-basics
title: PCB Layout Basics
type: note
domain: pcb
tags: [pcb, layout, routing]
difficulty: 2
status: draft
prerequisites: []
next: [kb-pcb-stackup-and-layers]
verified: false
updated: 2026-12-23
aliases: [board layout]
sources: [tb-5-13-pcb-design-with-kicad]
---

# PCB Layout Basics

Printed circuit board (PCB) layout turns a schematic into copper. Most of a layout's quality is decided by **placement**: if parts that talk to each other sit together and every current has a short loop, routing is easy.

## Order of work

1. Enter the fabricator's limits (track, clearance, drill, annular ring) as design rules.
2. Fix mechanical items: outline, mounting holes, connectors.
3. Place the microcontroller, then per-part support components: decoupling, crystal, regulator parts.
4. Route critical nets first: switching-regulator loops, crystal, differential pairs, fast clocks, analog inputs.
5. Route the rest, pour ground, stitch with vias, run the design rule check (DRC), view in 3D and print at 1:1 to test footprints.

## Track width for current

The IPC-2221 estimate is $I = k\,\Delta T^{0.44} A^{0.725}$, with $A$ the cross-section in square mils, $\Delta T$ the temperature rise in degrees C, $k = 0.048$ for outer and $0.024$ for inner layers. For 1 A, 10 C rise, outer layer, 35 um (1 oz/ft²) copper: $A \approx 16$ mil², width about 0.30 mm. Go wider when space allows; also check voltage drop.

## Placement rules

| Item | Rule |
|---|---|
| Decoupling capacitor | At the power pin, short path to the pin and to the ground plane |
| Crystal and load capacitors | Next to the oscillator pins, no fast signals beneath |
| Electrostatic discharge (ESD) protection | At the connector, before the trace goes anywhere else |
| Switching regulator | Follow the datasheet's example layout; minimise the hot loop |
| Test points, debug header | Reachable with a probe after assembly |

## Pitfalls

- Trusting a library footprint without comparing it with the datasheet drawing (pin 1, pitch, mirrored view).
- Connectors facing inward or blocked by tall parts.
- Vias in solder pads without filling: solder wicks away.
- Large copper on one pad of a small part only: tombstoning or cold joints.
- Auto-routing before placement is right.

## Related

- [[pcb-stackup-and-layers]]
- [[kicad-workflow]]
- [[schematic-design-practices]]
- [[grounding-and-return-paths]]
- [[decoupling-capacitors]]
- [[crystal-oscillators]]
- [[design-for-test-and-bring-up]]

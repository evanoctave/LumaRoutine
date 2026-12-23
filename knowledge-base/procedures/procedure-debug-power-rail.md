---
id: kb-procedure-debug-power-rail
title: "Procedure: debug a power rail"
type: procedure
domain: electronics
tags: [procedure, power, regulator, bench]
difficulty: 3
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [rail fault]
sources: [tb-5-06-power-regulation, tb-5-15-hardware-troubleshooting-and-bring-up]
---

# Procedure: debug a power rail

## When to use
A supply rail is absent, low, noisy, hot, or collapses when the load switches.

## What you need
Multimeter, scope, current-limited bench supply, regulator datasheet, schematic.

Safety: low-voltage DC boards only, never mains or the primary side of a power supply. Set current limit before power. Parts in a fault can burn a finger. Power off before moving solder.

## Decision path
```mermaid
flowchart TD
  A["Bad rail"] --> B{"Shorted unpowered?"}
  B -->|yes| C["Isolate the short"]
  B -->|no| D{"Input correct at regulator?"}
  D -->|no| E["Fuse, protection, connector"]
  D -->|yes| F{"Enable asserted?"}
  F -->|no| G["Fix enable or sequencing"]
  F -->|yes| H{"Output ok with load removed?"}
  H -->|yes| I["Overload or dropout"]
  H -->|no| J["Regulator circuit"]
```

## Steps
1. **Unpowered resistance** from rail to ground; compare with a good board if you have one. Near zero: suspect a bridged pin, a failed ceramic capacitor or a damaged IC.
2. **Isolate a short** by lifting the series ferrite, resistor or jumper that feeds each branch. To locate it, inject a voltage no higher than the rail's rating with a low current limit and find the warm part (finger near, thermal camera, or isopropyl alcohol evaporating).
3. **Input:** measure at the regulator pins. Healthy: within the datasheet input range. Missing: trace back through fuse, [[reverse-polarity-protection]] and connector.
4. **Enable and power-good** pins: healthy logic levels per datasheet.
5. **Output without load** (open the jumper or ferrite). Healthy: nominal. Wrong: check feedback divider values, $V_{out}$ equation in the datasheet, output capacitor type and value.
6. **Load it** and watch with the scope. For a linear regulator check dropout, $V_{in} - V_{out}$, and heat $P = (V_{in}-V_{out}) I$; 12 V to 3.3 V at 200 mA is 1.74 W, enough to trip thermal protection on a small package ([[linear-voltage-regulators]]).
7. **Switching regulator:** view the switch node with a short ground. Healthy: regular pulses. Bursts or erratic pulses: inductor saturation, current limit, poor layout or missing input capacitor ([[switching-regulators]]).
8. **Dips on events** (radio transmit, motor start): single-shot trigger on the falling rail. Add bulk capacitance, separate the motor supply, check wire resistance and USB current limits.
9. **Record** the found cause and new idle current.

## Healthy result
Voltage within the tolerance of every load, ripple as expected from the datasheet, current matching the [[power-budgeting|budget]], temperature acceptable after ten minutes.

## Common dead ends
- Replacing the regulator when the load is the fault.
- Measuring with the multimeter only, which averages away short dips.

## Pitfalls
- A ceramic capacitor's capacitance drops under DC bias.
- Some linear regulators oscillate with the wrong output capacitor ESR (equivalent series resistance).
- Back-feeding the rail from a programmer or serial adapter fakes a partial voltage.

## Related
[[bench-power-supply-usage]], [[decoupling-capacitors]], [[brown-out-detection]], [[procedure-new-board-bring-up]], [[reading-datasheets]]

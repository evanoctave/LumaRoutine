---
id: kb-esd-protection
title: ESD protection
type: note
domain: electronics
tags: [protection, esd, tvs]
difficulty: 3
status: draft
prerequisites: [kb-zener-and-tvs-diodes]
next: []
verified: false
updated: 2026-12-23
aliases: [electrostatic discharge]
sources: [tb-5-09-signal-integrity, tb-5-12-schematics-datasheets-component-selection]
---

# ESD protection

Electrostatic discharge (ESD) is a very fast, high-voltage pulse from a charged person, cable or tool. It can destroy a chip outright or weaken it so it fails later. Protection gives the pulse a short, low-inductance path to ground or chassis that avoids the sensitive pin.

## Essentials

Two kinds of rating, not interchangeable:

| Test | Model | Meaning |
|---|---|---|
| Human body model (HBM), a component rating | 100 pF through 1.5 kΩ | survival during handling and assembly |
| IEC 61000-4-2, a system test | 150 pF through 330 Ω | discharges into the finished product; contact levels 2, 4, 6, 8 kV |

A chip's HBM figure does not show it will survive an IEC strike on a connector.

```
 connector --+--[ R series ]--- MCU pin
             |
           [TVS]
             |
 GND --------+   (short, wide, via at the pad)
```

A transient voltage suppressor (TVS) is a diode built to clamp short, large pulses. Choose: standoff voltage at or above the normal signal voltage, clamping voltage the pin can survive with the series resistor limiting current, and capacitance low enough for the data rate.

Inductance matters because $V = L\,\dfrac{di}{dt}$: an assumed 10 nH of trace with 30 A rising in 1 ns adds 300 V on top of the clamp voltage.

Handling: wrist strap to a grounded mat, parts kept in shielding bags, touch ground before the board.

## Pitfalls

- Placing the TVS near the microcontroller instead of at the connector.
- A long thin trace from the TVS to ground.
- Routing the signal so it branches to the chip before reaching the TVS.
- High-capacitance protection on a fast bus, which destroys the signal edges.
- Relying on the chip's internal clamp diodes for externally exposed pins.
- Concluding that no visible failure means no damage.

## Related

- [[zener-and-tvs-diodes]]
- [[diodes]]
- [[grounding-and-return-paths]]
- [[pcb-layout-basics]]
- [[reverse-polarity-protection]]
- [[schematic-design-practices]]

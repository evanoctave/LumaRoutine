---
id: kb-moc-electronics
title: "Map of content: electronics"
type: moc
domain: electronics
tags: [electronics, moc]
difficulty: 1
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [electronics map]
sources: [tb-5-01-circuit-analysis-dc, tb-5-02-transient-and-ac-analysis, tb-5-03-diodes-and-bjts, tb-5-04-mosfets, tb-5-05-operational-amplifiers, tb-5-06-power-regulation, tb-5-08-analog-digital-interfacing]
---

# Map of content: electronics

Start at [[HOME]] for other disciplines. This map covers the notes planned for the vault's `electronics/` directory.

## Circuit laws and analysis

- [[ohms-law-and-power]]: open this when computing a current, voltage or wattage.
- [[kirchhoffs-laws]]: open this when a circuit has more than one loop or node.
- [[voltage-dividers]]: open this when scaling a voltage down or reading a resistive sensor.
- [[thevenin-and-norton]]: open this when a voltage sags when you connect a load.
- [[rc-circuits-and-time-constants]]: open this when you need a delay, settling time or edge speed.
- [[rl-and-rlc-circuits]]: open this when you see overshoot or ringing.
- [[impedance-and-reactance]]: open this when frequency enters the calculation.

## Passive components and filters

- [[resistors-and-tolerances]]: open this when picking a resistor value, rating or tolerance.
- [[capacitors]]: open this when choosing a capacitor type or voltage rating.
- [[inductors]]: open this when choosing an inductor or ferrite bead.
- [[passive-filters]]: open this when noise must be removed with R, C or L.
- [[decoupling-capacitors]]: open this when placing capacitors around a chip or chasing random resets.
- [[crystal-oscillators]]: open this when a clock will not start or is off frequency.

## Diodes and transistors

- [[diodes]]: open this when current must flow one way only.
- [[zener-and-tvs-diodes]]: open this when a voltage must be clamped.
- [[leds-and-current-limiting]]: open this when lighting an LED from a pin.
- [[bjt-as-a-switch]]: open this when a pin must switch a small load with an NPN or PNP part.
- [[mosfet-as-a-switch]]: open this when switching real current efficiently.

## Analog circuits and sensing

- [[op-amp-basics]]: open this when an amplifier behaves unlike the ideal formula.
- [[op-amp-configurations]]: open this when you need the gain formula for a standard circuit.
- [[comparators-and-hysteresis]]: open this when a slow or noisy signal must become a clean logic level.
- [[adc-front-ends]]: open this when connecting a signal to an analog-to-digital converter.
- [[analog-sensor-interfaces]]: open this when wiring a thermistor, bridge or current sensor.

## Power

- [[linear-voltage-regulators]]: open this when making a quiet rail with modest drop and heat.
- [[switching-regulators]]: open this when efficiency matters or the voltage must step up.
- [[power-budgeting]]: open this when adding up what the supply must deliver.
- [[battery-basics]]: open this when choosing a cell or estimating runtime.
- [[reverse-polarity-protection]]: open this when a battery or connector could be fitted backwards.

## Loads, interfacing and protection

- [[logic-families-and-thresholds]]: open this when asking whether one chip reads another correctly.
- [[level-shifting]]: open this when joining parts with different supply voltages.
- [[esd-protection]]: open this when a signal leaves the board.
- [[flyback-diodes-and-inductive-loads]]: open this when switching a coil, solenoid or motor.
- [[h-bridges]]: open this when a motor must run in both directions.
- [[relays-and-optocouplers]]: open this when you need isolation or must switch a separate circuit.

## Signal integrity and PCB design

- [[signal-integrity-basics]]: open this when fast edges misbehave.
- [[grounding-and-return-paths]]: open this when analog readings move when something else switches.
- [[transmission-lines-and-termination]]: open this when a trace or cable is long compared with the edge.
- [[emi-basics]]: open this when a board emits or picks up interference.
- [[schematic-design-practices]]: open this when drawing or reviewing a schematic.
- [[pcb-layout-basics]]: open this when placing and routing a board.
- [[pcb-stackup-and-layers]]: open this when choosing layer count and order.
- [[kicad-workflow]]: open this when taking a design from schematic to fabrication files.
- [[design-for-test-and-bring-up]]: open this when adding test points before ordering.

## Bench skills and reading documents

- [[multimeter-usage]]: open this when measuring voltage, current, resistance or continuity.
- [[oscilloscope-basics]]: open this when you need to see a waveform.
- [[logic-analyzer-basics]]: open this when you need to decode digital traffic.
- [[bench-power-supply-usage]]: open this when powering a new board with a current limit.
- [[soldering-basics]]: open this when making or repairing a joint.
- [[reading-datasheets]]: open this when deciding whether a part fits.

## Suggested reading order

1. [[ohms-law-and-power]], [[kirchhoffs-laws]], [[voltage-dividers]], [[thevenin-and-norton]], [[resistors-and-tolerances]], [[multimeter-usage]]
2. [[capacitors]], [[inductors]], [[rc-circuits-and-time-constants]], [[rl-and-rlc-circuits]], [[impedance-and-reactance]], [[passive-filters]]
3. [[diodes]], [[zener-and-tvs-diodes]], [[leds-and-current-limiting]], [[bjt-as-a-switch]], [[mosfet-as-a-switch]], [[flyback-diodes-and-inductive-loads]], [[h-bridges]], [[relays-and-optocouplers]]
4. [[op-amp-basics]], [[op-amp-configurations]], [[comparators-and-hysteresis]], [[adc-front-ends]], [[analog-sensor-interfaces]]
5. [[linear-voltage-regulators]], [[switching-regulators]], [[decoupling-capacitors]], [[power-budgeting]], [[battery-basics]], [[reverse-polarity-protection]]
6. [[logic-families-and-thresholds]], [[level-shifting]], [[esd-protection]], [[crystal-oscillators]], [[reading-datasheets]]
7. [[bench-power-supply-usage]], [[oscilloscope-basics]], [[logic-analyzer-basics]], [[soldering-basics]]
8. [[schematic-design-practices]], [[grounding-and-return-paths]], [[signal-integrity-basics]], [[transmission-lines-and-termination]], [[emi-basics]], [[pcb-stackup-and-layers]], [[pcb-layout-basics]], [[design-for-test-and-bring-up]], [[kicad-workflow]]

## Textbook chapters

`tb-5-01-circuit-analysis-dc`, `tb-5-02-transient-and-ac-analysis`, `tb-5-03-diodes-and-bjts`, `tb-5-04-mosfets`, `tb-5-05-operational-amplifiers`, `tb-5-06-power-regulation`, `tb-5-07-digital-logic`, `tb-5-08-analog-digital-interfacing`, `tb-5-09-signal-integrity`, `tb-5-12-schematics-datasheets-component-selection`, `tb-5-13-pcb-design-with-kicad`, `tb-5-14-test-equipment-oscilloscopes-logic-analyzers`, `tb-5-15-hardware-troubleshooting-and-bring-up`.

## Reference sheets

- [[sheet-electronics-formulas]]
- [[sheet-resistor-colour-codes-and-e-series]]
- [[sheet-si-prefixes-and-units]]

## Procedures

- [[procedure-debug-power-rail]]
- [[procedure-measure-with-oscilloscope]]
- [[procedure-read-a-datasheet]]
- [[procedure-new-board-bring-up]]
- [[procedure-read-a-reference-manual]]

## Snippets

- [[snippet-debounce-counter]]
- [[snippet-moving-average]]
- [[snippet-iir-low-pass]]
- [[snippet-lookup-table-interpolation]]

## Related

- [[moc-embedded]]
- [[moc-protocols]]
- [[moc-digital]]
- [[moc-math]]

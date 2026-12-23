---
id: kb-moc-digital
title: "Map of content: digital logic"
type: moc
domain: digital
tags: [digital, moc]
difficulty: 1
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [digital map, digital logic map, FPGA map]
sources: [tb-5-07-digital-logic, tb-5-10-fpga-fundamentals, tb-5-11-verilog-and-systemverilog]
---

# Map of content: digital logic

Start at [[HOME]] for other disciplines. This map covers every note in the vault's `digital/` directory.

## Logic fundamentals

- [[boolean-algebra]]: open this when a condition or truth table needs simplifying.
- [[logic-gates]]: open this when you need a truth table, delay terms or input thresholds.
- [[combinational-logic]]: open this when a signal glitches or a latch was inferred.
- [[multiplexers-and-decoders]]: open this when selecting among signals, devices or addresses.
- [[adders-and-alus]]: open this when carry and overflow flags are confusing.

## State and storage

- [[sequential-logic]]: open this when designing registers, enables or resets.
- [[flip-flops-and-latches]]: open this when level versus edge behavior matters.
- [[counters-and-shift-registers]]: open this when dividing a clock or converting serial data.
- [[finite-state-machines-hardware]]: open this when logic has modes and transitions.

## Timing and clocks

- [[setup-and-hold-time]]: open this when computing a maximum clock rate or interface margin.
- [[metastability]]: open this when an asynchronous input enters clocked logic.
- [[clock-domain-crossing]]: open this when data moves between two clocks.
- [[timing-constraints]]: open this when the FPGA tool reports negative slack or unconstrained paths.

## Verilog and FPGA

- [[verilog-essentials]]: open this when you need the syntax and lint commands.
- [[blocking-vs-nonblocking-assignments]]: open this when simulation is off by a cycle.
- [[synthesis-vs-simulation]]: open this when the board disagrees with the simulator.
- [[testbenches]]: open this when writing a self-checking simulation.
- [[fpga-architecture]]: open this when estimating what fits, or choosing FPGA versus microcontroller.

## Suggested reading order

1. [[boolean-algebra]], [[logic-gates]], [[combinational-logic]]
2. [[multiplexers-and-decoders]], [[adders-and-alus]]
3. [[sequential-logic]], [[flip-flops-and-latches]], [[counters-and-shift-registers]]
4. [[setup-and-hold-time]], [[metastability]]
5. [[verilog-essentials]], [[blocking-vs-nonblocking-assignments]], [[finite-state-machines-hardware]]
6. [[testbenches]], [[synthesis-vs-simulation]]
7. [[fpga-architecture]], [[clock-domain-crossing]], [[timing-constraints]]

## Textbook chapters

`tb-5-07-digital-logic` · `tb-5-10-fpga-fundamentals` · `tb-5-11-verilog-and-systemverilog` · `tb-3-01-computer-organization-and-data-representation` · `tb-3-05-pipelines-caches-and-memory-hierarchy`

## Reference sheets, procedures and snippets

- Sheets: [[sheet-verilog-syntax]], [[sheet-powers-of-two-and-number-conversions]], [[sheet-serial-protocol-comparison]]
- Procedures: [[procedure-measure-with-oscilloscope]], [[procedure-debug-timing-jitter]], [[procedure-debug-spi-bus]]
- Snippets: [[snippet-debounce-counter]], [[snippet-switch-state-machine]], [[snippet-bit-field-extract-insert]]
- Glossary: [[glossary-digital-logic]]

## Neighboring maps

[[moc-electronics]] · [[moc-architecture]] · [[moc-embedded]] · [[moc-math]]

---
id: kb-timing-constraints
title: "Timing constraints"
type: note
domain: digital
tags: [digital, fpga, timing, sdc]
difficulty: 4
status: draft
prerequisites: [kb-setup-and-hold-time]
next: []
verified: false
updated: 2026-12-23
aliases: [SDC, XDC, static timing analysis, false path]
sources: [tb-5-10-fpga-fundamentals]
---

# Timing constraints

Timing constraints tell the synthesis and place-and-route tools how fast your clocks are and when data arrives at or must leave the pins. Static timing analysis then checks every constrained path for setup and hold. An unconstrained path is not checked.

## Common commands

The format is SDC (Synopsys Design Constraints), a Tcl syntax; AMD/Xilinx XDC files use it with extensions. Support varies by tool, so check its constraint guide.

```tcl
create_clock -name sys_clk -period 10.000 [get_ports clk]

# External device timing relative to sys_clk (example values)
set_input_delay  -clock sys_clk -max 3.0 [get_ports din]
set_input_delay  -clock sys_clk -min 1.0 [get_ports din]
set_output_delay -clock sys_clk -max 2.0 [get_ports dout]
set_output_delay -clock sys_clk -min -0.5 [get_ports dout]

# Asynchronous input that goes into a synchronizer
set_false_path -from [get_ports button]
```

Also: `set_clock_groups -asynchronous` (unrelated clocks), `set_multicycle_path` (data has N cycles; adjust hold too), `set_max_delay` (bound a specific path).

## Reading the report

- **WNS** (worst negative slack) and **WHS** (worst hold slack) are Vivado's names; negative means failure.
- For each failing path, look at source and destination registers, logic levels, and routing delay.
- Fix the design first: pipeline, reduce logic depth, register outputs. See [[pipelining]].

## Pitfalls

- "Timing met" with missing clock or I/O constraints means nothing. Run the tool's unconstrained-path report.
- Using `set_false_path` or clock groups to hide a real crossing. The crossing still needs a synchronizer, see [[clock-domain-crossing]].
- A multicycle setup of 2 without the matching `-hold 1` leaves the tool enforcing an unintended hold relationship.
- Period in the wrong unit: the value above is in nanoseconds (100 MHz).
- Copying another board's constraints file without checking pins and clock frequency.

## Related

[[setup-and-hold-time]] · [[fpga-architecture]] · [[clock-domain-crossing]] · [[synthesis-vs-simulation]] · [[clock-trees-and-plls]]

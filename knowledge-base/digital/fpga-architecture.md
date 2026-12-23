---
id: kb-fpga-architecture
title: "FPGA architecture"
type: note
domain: digital
tags: [digital, fpga]
difficulty: 2
status: draft
prerequisites: [kb-flip-flops-and-latches]
next: [kb-timing-constraints]
verified: false
updated: 2026-12-23
aliases: [FPGA, LUT, block RAM, bitstream]
sources: [tb-5-10-fpga-fundamentals]
---

# FPGA architecture

A field-programmable gate array (FPGA) is a chip of small configurable logic elements and programmable wiring. You do not run a program on it; a configuration file (bitstream) sets what circuit it is.

## Building blocks

| Block | What it is |
|---|---|
| LUT (lookup table) | $2^k$ stored bits addressed by $k$ inputs: any $k$-input function. $k = 4$ in Lattice iCE40, 6 in AMD/Xilinx 7 series |
| Flip-flop | Paired with LUTs for registered logic |
| Carry chain | Fast dedicated path for adders and counters |
| Block RAM | Dedicated synchronous memory |
| DSP (digital signal processing) slice | Hardware multiply and accumulate; not on every part |
| Clock resources | Low-skew clock networks and PLLs (phase-locked loops) |
| I/O blocks | Pins with selectable voltage standards |

Many FPGAs hold configuration in volatile SRAM (static random-access memory) and load it from external flash at power-up; others have on-chip non-volatile memory. Check the family datasheet.

## Versus a microcontroller

| Use an FPGA when | Use a microcontroller when |
|---|---|
| You need parallel or cycle-exact behavior | Sequential control logic is enough |
| A custom or unusual high-speed interface | Built-in peripherals cover the job |
| Fixed, deterministic latency | Lowest cost, power and effort matter |

## Toolflow

Synthesis, place, route, static timing analysis, bitstream, program. Open tools include Yosys (synthesis) and nextpnr (place and route) for supported families such as iCE40.

## Pitfalls

- Asynchronous (combinational) read of a large memory cannot use block RAM and consumes LUTs instead.
- Resetting every bit of a memory array prevents block RAM inference.
- Generating clocks from logic instead of the clock network.
- Wrong pin assignment or I/O voltage standard can damage hardware; check the board schematic.
- Judging size by LUT count alone while routing, block RAM or clock resources run out.

## Related

[[timing-constraints]] · [[synthesis-vs-simulation]] · [[verilog-essentials]] · [[multiplexers-and-decoders]] · [[clock-trees-and-plls]]

---
id: kb-synthesis-vs-simulation
title: "Synthesis vs simulation"
type: note
domain: digital
tags: [digital, verilog, synthesis, simulation]
difficulty: 3
status: draft
prerequisites: [kb-verilog-essentials]
next: [kb-testbenches]
verified: false
updated: 2026-12-23
aliases: [synthesizable, simulation mismatch]
sources: [tb-5-10-fpga-fundamentals, tb-5-11-verilog-and-systemverilog]
---

# Synthesis vs simulation

Simulation executes your HDL (hardware description language) as an event-driven program; synthesis translates it into gates, lookup tables and flip-flops. Only a subset of the language is synthesizable, and code can simulate one way and be built another.

## What differs

| Construct | Simulation | Synthesis |
|---|---|---|
| `#10` delays | Waits | Ignored |
| `$display`, `$finish`, `$fatal` | Run | Not hardware |
| `initial` | Runs once | Usually only for FPGA register or memory initial values; tool-dependent |
| Sensitivity list | Obeyed literally | Combinational logic built regardless |
| `x` | A distinct value | Don't-care freedom; real wires are 0 or 1 |
| Gate and wire delay | Zero in RTL simulation | Real, checked by static timing analysis |

RTL means register-transfer level: the description before synthesis.

## Flow

```mermaid
flowchart LR
    R[RTL] --> S[RTL simulation]
    R --> Y[Synthesis] --> P[Place and route] --> T[Static timing analysis] --> B[Bitstream]
```

## Pitfalls

- `always @(a)` that also reads `b`: simulation ignores changes on `b`, hardware does not. Use `always @*`.
- `if (sel)` with `sel = x` takes the `else` branch in simulation, hiding an uninitialized signal. Add checks with `===` in the testbench.
- `casex` treats unknowns in the selector as wildcards and can hide bugs; prefer `case`, or `casez` with care.
- Synthesis pragmas such as `full_case` change hardware without changing simulation.
- Believing a passing RTL simulation proves timing or clock-crossing safety. It proves neither, see [[timing-constraints]] and [[clock-domain-crossing]].
- Ignoring synthesis warnings about inferred latches, removed logic or multiple drivers.

## Related

[[verilog-essentials]] · [[testbenches]] · [[timing-constraints]] · [[blocking-vs-nonblocking-assignments]] · [[fpga-architecture]]

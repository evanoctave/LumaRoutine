---
id: kb-flip-flops-and-latches
title: "Flip-flops and latches"
type: note
domain: digital
tags: [digital, storage, verilog]
difficulty: 2
status: draft
prerequisites: [kb-sequential-logic]
next: [kb-setup-and-hold-time]
verified: false
updated: 2026-12-23
aliases: [D flip-flop, D latch, register]
sources: [tb-5-07-digital-logic]
---

# Flip-flops and latches

Both store one bit. A **latch** is level-sensitive: while its enable is active the output follows the input (it is transparent), and it holds when the enable goes inactive. A **flip-flop** is edge-triggered: it copies the input only at a clock edge.

## Timing difference

```text
clk    __|‾‾‾‾‾|_____|‾‾‾‾‾|_____
d      _____|‾‾‾‾‾‾‾‾‾‾‾|__|‾|___
latch  _____|‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾   follows d while clk = 1, holds while 0
flop   ______________|‾‾‾‾‾‾‾‾‾‾‾   changes only at rising edges
```

In the drawing the pulse on `d` while the clock is low is ignored by both.

## Types and equations

| Element | Next state |
|---|---|
| SR latch | set $S$, reset $R$; $S=R=1$ is forbidden |
| D latch / D flip-flop | $Q^+ = D$ |
| T flip-flop | $Q^+ = Q \oplus T$ |
| JK flip-flop | $Q^+ = J\overline{Q} + \overline{K}Q$ |

A D flip-flop is commonly built as two latches in series on opposite clock phases (master and slave).

## In Verilog

```verilog
module storage (
    input  wire clk,
    input  wire d,
    output reg  q_latch,
    output reg  q_flop
);
    /* verilator lint_off LATCH */
    always @* if (clk) q_latch = d;       // latch, here on purpose
    /* verilator lint_on LATCH */
    always @(posedge clk) q_flop <= d;    // flip-flop
endmodule
```

## Pitfalls

- Inferring a latch by accident: an `if` without `else`, or a `case` without `default`, in a combinational block. Read synthesis warnings.
- Calling a latch a flip-flop when debugging timing; their timing analysis differs.
- Using latches in an FPGA design without a reason. They complicate timing analysis.
- Ignoring the data stability window around the capturing edge, see [[setup-and-hold-time]] and [[metastability]].

## Related

[[sequential-logic]] · [[setup-and-hold-time]] · [[metastability]] · [[counters-and-shift-registers]] · [[synthesis-vs-simulation]]

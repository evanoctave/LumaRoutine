---
id: kb-verilog-essentials
title: "Verilog essentials"
type: note
domain: digital
tags: [digital, verilog, hdl]
difficulty: 2
status: draft
prerequisites: [kb-combinational-logic, kb-sequential-logic]
next: [kb-blocking-vs-nonblocking-assignments]
verified: false
updated: 2026-12-23
aliases: [Verilog, HDL, SystemVerilog]
sources: [tb-5-11-verilog-and-systemverilog]
---

# Verilog essentials

Verilog is a hardware description language (HDL): you describe circuits that all operate at once, not a sequence of instructions. SystemVerilog is its successor standard (IEEE 1800) and adds `logic`, `always_ff`, `always_comb` and verification features.

## The core

| Construct | Meaning |
|---|---|
| `module m(input wire a, output reg y);` | Block with ports |
| `wire` / `reg` | Driven by `assign` or an instance / assigned in `always` (not necessarily a register) |
| `assign y = a & b;` | Continuous combinational logic |
| `always @*` | Combinational block, use `=` |
| `always @(posedge clk)` | Clocked block, use `<=` |
| `8'hA5`, `4'b1010` | Sized literals |
| `{a, b}`, `{4{a}}` | Concatenate, replicate |
| `&v`, `\|v`, `^v` | Reduction AND, OR, XOR |
| `==` vs `===` | Unknown-propagating vs exact 4-state compare |
| `parameter W = 8` | Compile-time constant |

Values are 4-state: `0`, `1`, `x` (unknown), `z` (high impedance).

```verilog
`default_nettype none

module pwm_core #(parameter W = 8) (
    input  wire         clk,
    input  wire         rst,
    input  wire [W-1:0] duty,
    output wire         out
);
    reg [W-1:0] cnt;
    always @(posedge clk)
        if (rst) cnt <= {W{1'b0}};
        else     cnt <= cnt + 1'b1;

    assign out = (cnt < duty);   // high for duty out of 2^W clocks
endmodule

`default_nettype wire
```

## Check it with open tools

```text
iverilog -g2012 -Wall -o sim design.v tb.v && vvp sim
verilator --lint-only -Wall design.v
```

## Pitfalls

- Without `` `default_nettype none ``, a misspelled signal silently becomes a new 1-bit wire.
- Width mismatches truncate or zero-extend quietly; lint to catch them.
- Unsized literals are at least 32 bits and distort concatenations and comparisons.
- Driving one signal from two `always` blocks.
- Reading a `for` loop as time sequence: synthesis unrolls it into parallel hardware.

## Related

[[blocking-vs-nonblocking-assignments]] · [[synthesis-vs-simulation]] · [[testbenches]] · [[sheet-verilog-syntax]] · [[pwm]]

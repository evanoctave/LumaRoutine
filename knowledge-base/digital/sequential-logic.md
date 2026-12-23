---
id: kb-sequential-logic
title: "Sequential logic"
type: note
domain: digital
tags: [digital, logic, clock, verilog]
difficulty: 2
status: draft
prerequisites: [kb-combinational-logic]
next: [kb-flip-flops-and-latches]
verified: false
updated: 2026-12-23
aliases: [synchronous design, registers]
sources: [tb-5-07-digital-logic, tb-5-11-verilog-and-systemverilog]
---

# Sequential logic

Sequential logic has memory: its outputs depend on stored state as well as present inputs. In a synchronous design all state lives in flip-flops that update on the same clock edge, and combinational logic computes the next state between edges.

## The synchronous template

```text
 inputs --> [ combinational logic ] --next--> [ flip-flops ] --state--> outputs
                     ^                             ^                |
                     |                             | clk            |
                     +------------------------------------------------+
```

$$\text{state}_{n+1} = F(\text{state}_n, \text{input}_n)$$

## In Verilog

```verilog
module reg_en_rst #(parameter W = 8) (
    input  wire         clk,
    input  wire         rst,   // synchronous, active high
    input  wire         en,
    input  wire [W-1:0] d,
    output reg  [W-1:0] q
);
    always @(posedge clk) begin
        if (rst)     q <= {W{1'b0}};
        else if (en) q <= d;
    end
endmodule
```

A missing `else` here is correct: a flip-flop holds its value when not written. In a combinational block the same omission infers a latch.

## Reset choices

| Reset | Behavior | Watch out for |
|---|---|---|
| Synchronous | Acts on a clock edge | Needs a running clock |
| Asynchronous | Acts immediately | Release must be synchronized to the clock |

The usual compromise is asynchronous assert, synchronous deassert: a two-flip-flop chain drives the reset of everything else.

## Pitfalls

- Gating the clock with ordinary logic to stop a register. Use a clock enable; glitches on a gated clock create extra edges.
- Releasing an asynchronous reset near a clock edge violates recovery or removal time, so some flip-flops leave reset a cycle before others.
- Mixing blocking assignments into clocked blocks, see [[blocking-vs-nonblocking-assignments]].
- Assuming registers power up to zero. That depends on the device and technology; reset what matters.
- Creating divided clocks in logic instead of using enables or the clock manager.

## Related

[[flip-flops-and-latches]] · [[finite-state-machines-hardware]] · [[counters-and-shift-registers]] · [[setup-and-hold-time]] · [[reset-sources]]

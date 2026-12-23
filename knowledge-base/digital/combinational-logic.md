---
id: kb-combinational-logic
title: "Combinational logic"
type: note
domain: digital
tags: [digital, logic, verilog]
difficulty: 2
status: draft
prerequisites: [kb-logic-gates]
next: [kb-sequential-logic]
verified: false
updated: 2026-12-23
aliases: [glitch, hazard, critical path]
sources: [tb-5-07-digital-logic, tb-5-11-verilog-and-systemverilog]
---

# Combinational logic

Combinational logic is logic whose outputs depend only on the present inputs: there is no memory and no clock. After the inputs change, the outputs are wrong or unsettled for a while, then become correct.

## Timing

- **Critical path:** the input-to-output route with the largest summed propagation delay. It limits the clock rate, see [[setup-and-hold-time]].
- **Short path:** the route with the smallest contamination delay. It matters for hold time.
- **Glitch (hazard):** a temporary wrong value caused by paths of unequal delay. In $f = ab + \overline{a}c$ with $b=c=1$, changing $a$ can produce a brief 0; adding the consensus term $bc$ covers that single-input change.

```text
a      ____|‾‾‾‾‾‾‾‾      f should stay 1 (b = c = 1)
f      ‾‾‾‾‾‾‾|_|‾‾‾      brief dip when a changes
```

## In Verilog

Use `always @*` (or SystemVerilog `always_comb`) with blocking `=`, and assign every output on every path.

```verilog
module priority_enc (
    input  wire [3:0] req,
    output reg  [1:0] idx,
    output reg        valid
);
    always @* begin
        idx   = 2'd0;              // defaults prevent inferred latches
        valid = 1'b1;
        if      (req[3]) idx = 2'd3;
        else if (req[2]) idx = 2'd2;
        else if (req[1]) idx = 2'd1;
        else if (!req[0]) valid = 1'b0;
    end
endmodule
```

## Pitfalls

- A signal not assigned in some branch infers a latch: the tool must remember the old value. See [[flip-flops-and-latches]].
- A hand-written, incomplete sensitivity list makes simulation disagree with hardware, see [[synthesis-vs-simulation]].
- A combinational loop (output feeding its own input with no register) oscillates or behaves unpredictably.
- Using a combinational signal as a clock or asynchronous reset: its glitches become real events.
- Sampling a combinational output from another clock domain. Register it first, see [[clock-domain-crossing]].

## Related

[[sequential-logic]] · [[multiplexers-and-decoders]] · [[adders-and-alus]] · [[boolean-algebra]] · [[blocking-vs-nonblocking-assignments]]

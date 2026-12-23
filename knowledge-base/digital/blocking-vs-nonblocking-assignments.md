---
id: kb-blocking-vs-nonblocking-assignments
title: "Blocking vs nonblocking assignments"
type: note
domain: digital
tags: [digital, verilog, simulation]
difficulty: 3
status: draft
prerequisites: [kb-verilog-essentials]
next: [kb-synthesis-vs-simulation]
verified: false
updated: 2026-12-23
aliases: [blocking assignment, nonblocking assignment, <=]
sources: [tb-5-11-verilog-and-systemverilog]
---

# Blocking vs nonblocking assignments

A **blocking** assignment (`=`) updates its target immediately, so the next statement sees the new value. A **nonblocking** assignment (`<=`) evaluates its right side now and updates the target later in the same time step, so every statement triggered by that edge reads the old values, as real flip-flops do.

## The rule

| Block | Use |
|---|---|
| Clocked (`posedge`) | `<=` |
| Combinational (`always @*`) | `=` |
| Both kinds in one block | Do not |

## What changes

```verilog
module stages (
    input  wire clk, d,
    output reg  q_good,
    output reg  q_bad
);
    reg s1, t1;

    always @(posedge clk) begin   // two flip-flops in series
        s1     <= d;
        q_good <= s1;             // old s1
    end

    /* verilator lint_off BLKSEQ */
    always @(posedge clk) begin   // wrong on purpose: collapses to one stage
        t1    = d;
        q_bad = t1;               // new t1, i.e. d
    end
    /* verilator lint_on BLKSEQ */
endmodule
```

```text
edge:      1    2    3
d          1    0    0
q_good     x    1    0     (two-cycle delay)
q_bad      1    0    0     (one-cycle delay)
```

The table shows values just after each edge; `x` is the unknown initial value of `s1`.

Swapping registers shows the same point: `a <= b; b <= a;` swaps, while `a = b; b = a;` leaves both equal to the old `b`.

## Pitfalls

- Blocking assignments across two clocked blocks create a race: the result depends on which block the simulator happens to run first, and can differ from the synthesized circuit.
- Nonblocking assignments in combinational logic make intermediate values stale during evaluation and can cause simulation mismatch.
- "It simulated correctly" with `=` in clocked blocks often means statement order happened to be right.
- Testbenches that drive inputs with `=` exactly at the active edge race the design; drive on the opposite edge or use `<=`.

## Related

[[verilog-essentials]] · [[synthesis-vs-simulation]] · [[flip-flops-and-latches]] · [[testbenches]] · [[race-conditions]]

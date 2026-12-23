---
id: kb-finite-state-machines-hardware
title: "Finite state machines in hardware"
type: note
domain: digital
tags: [digital, fsm, verilog]
difficulty: 3
status: draft
prerequisites: [kb-sequential-logic]
next: [kb-testbenches]
verified: false
updated: 2026-12-23
aliases: [FSM, Moore, Mealy, state encoding]
sources: [tb-5-07-digital-logic, tb-5-11-verilog-and-systemverilog]
---

# Finite state machines in hardware

A finite state machine (FSM) is a state register plus combinational logic that computes the next state and outputs. In a **Moore** machine outputs depend only on state; in a **Mealy** machine they depend on state and current inputs, so they react a cycle earlier but can glitch with the inputs.

## Example: detect a rising edge (Moore)

```mermaid
stateDiagram-v2
    [*] --> LOW
    LOW --> EDGE: in=1
    EDGE --> HIGH: in=1
    EDGE --> LOW: in=0
    HIGH --> LOW: in=0
```

```verilog
module edge_fsm (
    input  wire clk, rst, in,
    output wire tick
);
    localparam [1:0] LOW = 2'd0, EDGE = 2'd1, HIGH = 2'd2;
    reg [1:0] state, next;

    always @(posedge clk)
        if (rst) state <= LOW;
        else     state <= next;

    always @* begin
        next = state;
        case (state)
            LOW:     if (in) next = EDGE;
            EDGE:    next = in ? HIGH : LOW;
            HIGH:    if (!in) next = LOW;
            default: next = LOW;
        endcase
    end

    assign tick = (state == EDGE);
endmodule
```

`in` must already be synchronous to `clk`, see [[metastability]].

## Encoding

| Encoding | Flip-flops for N states | Trade-off |
|---|---|---|
| Binary | $\lceil \log_2 N \rceil$ | Few registers, more decode logic |
| One-hot | $N$ | Simple decode, common in FPGAs |
| Gray | $\lceil \log_2 N \rceil$ | One bit changes on sequential transitions |

Synthesis tools may re-encode the state register.

## Pitfalls

- No `next = state;` default, which infers latches.
- No `default` branch or reset, leaving unused codes with no way out.
- Feeding an asynchronous input to the next-state logic: different state bits can see different values.
- Using a glitchy Mealy output as a clock, reset or write strobe.
- One giant machine where a counter plus a few states would do.

## Related

[[state-machines]] · [[table-driven-state-machines]] · [[protocol-state-machines]] · [[sequential-logic]] · [[snippet-switch-state-machine]]

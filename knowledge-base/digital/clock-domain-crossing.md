---
id: kb-clock-domain-crossing
title: "Clock domain crossing"
type: note
domain: digital
tags: [digital, timing, cdc, fifo, verilog]
difficulty: 4
status: draft
prerequisites: [kb-metastability]
next: [kb-timing-constraints]
verified: false
updated: 2026-12-23
aliases: [CDC, asynchronous FIFO, Gray code]
sources: [tb-5-10-fpga-fundamentals, tb-5-11-verilog-and-systemverilog]
---

# Clock domain crossing

A clock domain crossing (CDC) is a signal launched by one clock and captured by another with no fixed phase relationship. The capture will eventually hit the setup/hold window, so every crossing needs a structure that tolerates [[metastability]] and keeps multi-bit data consistent.

## Choose by what crosses

| What crosses | Structure |
|---|---|
| One slowly changing level | Two-flip-flop synchronizer |
| Single-cycle event | Toggle a bit at the source, synchronize it, XOR with its delayed copy |
| Occasional multi-bit word | Hold data stable, synchronize a request; acknowledge back |
| Multi-bit counter (+1 steps) | Gray-code it, then synchronize |
| Stream of data | Asynchronous first-in first-out (FIFO) buffer with Gray-coded pointers |

## Pulse synchronizer

```verilog
module pulse_cdc (
    input  wire clk_a, pulse_a,
    input  wire clk_b,
    output wire pulse_b
);
    reg       tog = 1'b0;
    reg [2:0] s   = 3'b000;
    always @(posedge clk_a) if (pulse_a) tog <= ~tog;
    always @(posedge clk_b) s <= {s[1:0], tog};
    assign pulse_b = s[2] ^ s[1];
endmodule
```

Source pulses must be spaced far enough apart (a few destination cycles) or two toggles cancel unseen.

## Gray code

Consecutive values differ in one bit, so a sample taken mid-change is either the old or the new count.

```c
#include <stdint.h>

static inline uint32_t bin_to_gray(uint32_t b) { return b ^ (b >> 1); }

static inline uint32_t gray_to_bin(uint32_t g) {
    for (uint32_t s = 16; s != 0; s >>= 1) g ^= g >> s;
    return g;
}
```

## Pitfalls

- Synchronizing bus bits independently: they can arrive in different cycles and form a value never sent.
- Gray-coding a value that can jump by more than one step.
- Combinational logic between domains: register the signal in the source domain first.
- Gray pointers with a FIFO depth that is not a power of two break the one-bit property at wrap.
- Telling the tool to ignore the path and believing that fixes it. A constraint only silences analysis, see [[timing-constraints]].

## Related

[[metastability]] · [[setup-and-hold-time]] · [[counters-and-shift-registers]] · [[producer-consumer]] · [[lock-free-spsc-queue]]

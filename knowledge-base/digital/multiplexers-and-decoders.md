---
id: kb-multiplexers-and-decoders
title: "Multiplexers and decoders"
type: note
domain: digital
tags: [digital, combinational, verilog]
difficulty: 2
status: draft
prerequisites: [kb-combinational-logic]
next: [kb-adders-and-alus]
verified: false
updated: 2026-12-23
aliases: [mux, demux, decoder, encoder, chip select]
sources: [tb-5-07-digital-logic]
---

# Multiplexers and decoders

A multiplexer (mux) copies one of several inputs to its output, chosen by a select value. A decoder turns an $n$-bit code into $2^n$ lines with exactly one active. A demultiplexer routes one input to the selected output; an encoder is the reverse of a decoder.

## Equations

2:1 mux: $y = \overline{s}\,a + s\,b$. A $2^n$:1 mux needs $n$ select bits. A $k$-input lookup table is a $2^k$:1 mux over stored bits, so it can implement any function of $k$ variables, see [[fpga-architecture]].

```verilog
module mux_dec (
    input  wire [7:0] a, b, c, d,
    input  wire [1:0] sel,
    input  wire       en,
    output reg  [7:0] y,
    output wire [3:0] onehot
);
    always @*
        case (sel)
            2'd0:    y = a;
            2'd1:    y = b;
            2'd2:    y = c;
            default: y = d;
        endcase

    assign onehot = en ? (4'b0001 << sel) : 4'b0000;
endmodule
```

## Where you meet them

- **Address decoding:** upper address bits select which peripheral or memory responds, see [[memory-mapped-io]].
- **Pin multiplexing:** a microcontroller mux connects one peripheral signal to a pin (the alternate-function setting on STM32), see [[gpio-modes]].
- **Chip selects:** a 3-to-8 decoder such as the 74HC138 drives eight select lines from three pins; its outputs are active low.
- **Scanning:** displays and key matrices share wires by selecting one row at a time.

## Pitfalls

- A `case` without `default` (or without all values) infers a latch.
- A long `if`/`else if` chain builds priority logic, deeper than a parallel `case`. Use it only when priority is intended.
- Forgetting a decoder's enable or active-low polarity, so every device is deselected or selected.
- Assuming mux or decoder outputs are glitch-free while the select changes.
- Confusing analog multiplexers (which pass a voltage both ways and add series resistance) with logic muxes.

## Related

[[combinational-logic]] · [[logic-gates]] · [[adders-and-alus]] · [[fpga-architecture]] · [[memory-map-cortex-m]]

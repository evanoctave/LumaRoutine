---
id: kb-counters-and-shift-registers
title: "Counters and shift registers"
type: note
domain: digital
tags: [digital, counter, shift-register, verilog]
difficulty: 2
status: draft
prerequisites: [kb-sequential-logic]
next: [kb-timing-constraints]
verified: false
updated: 2026-12-23
aliases: [LFSR, SIPO, PISO, clock divider]
sources: [tb-5-07-digital-logic]
---

# Counters and shift registers

A counter is a register that adds a step on each enabled clock edge. A shift register moves its bits one position per edge, which converts between serial and parallel data and delays signals.

## Formulas

- An $N$-bit counter wraps modulo $2^N$.
- A modulo-$M$ counter (0 to $M-1$) produces one tick every $M$ clocks: $f_{tick} = f_{clk}/M$.

## Tick generator and shift register

```verilog
module tick_shift #(parameter M = 10) (
    input  wire       clk, rst, sin,
    output wire       tick,
    output reg  [7:0] pdata
);
    reg [$clog2(M)-1:0] cnt;
    assign tick = (cnt == M - 1);

    always @(posedge clk) begin
        if (rst || tick) cnt <= 0;
        else             cnt <= cnt + 1'b1;

        if (rst)       pdata <= 8'h00;
        else if (tick) pdata <= {sin, pdata[7:1]};  // least significant bit first
    end
endmodule
```

`tick` is used as a clock **enable**, not as a new clock.

## Shift register types

| Type | Meaning | Typical use |
|---|---|---|
| SIPO | serial in, parallel out | Receivers, output expanders (74HC595) |
| PISO | parallel in, serial out | Transmitters, input expanders (74HC165) |
| LFSR | linear-feedback shift register (XOR of taps fed back) | Pseudo-random test patterns, CRC hardware |

A Serial Peripheral Interface (SPI) link is two shift registers exchanging contents, see [[spi]].

## Pitfalls

- Comparing against $M$ instead of $M-1$ gives a period of $M+1$. Microcontroller timers have the same off-by-one, see [[timers-and-counters]].
- Clocking other logic from a counter bit: it adds skew and a second clock domain.
- Shifting in the wrong bit order (universal asynchronous receiver-transmitter, UART, sends least significant bit first).
- Sampling a multi-bit binary counter from another clock: several bits change at once, see [[clock-domain-crossing]].
- An XOR-feedback LFSR started at all zeros stays there.

## Related

[[sequential-logic]] · [[timers-and-counters]] · [[uart]] · [[crc]] · [[baud-rate-and-timing-error]]

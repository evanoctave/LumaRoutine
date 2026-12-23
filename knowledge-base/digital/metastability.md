---
id: kb-metastability
title: "Metastability"
type: note
domain: digital
tags: [digital, timing, cdc, reliability]
difficulty: 3
status: draft
prerequisites: [kb-setup-and-hold-time]
next: [kb-clock-domain-crossing]
verified: false
updated: 2026-12-23
aliases: [synchronizer, MTBF, two-flop synchronizer]
sources: [tb-5-07-digital-logic, tb-5-10-fpga-fundamentals]
---

# Metastability

Metastability is what happens when a flip-flop samples data that changes inside its setup/hold window: the output can linger between 0 and 1, or take unusually long to settle, before resolving to an unpredictable value. It cannot be eliminated for asynchronous inputs, only made very unlikely to matter.

## Failure rate

Mean time between failures (MTBF) of a synchronizer:

$$MTBF = \frac{e^{t_r/\tau}}{T_0 \, f_{clk} \, f_{data}}$$

$t_r$ is the time allowed to resolve, $\tau$ and $T_0$ are flip-flop process constants from the vendor, $f_{data}$ is the rate of input transitions.

Illustrative numbers (not a real device): $\tau = 50$ ps, $T_0 = 100$ ps, $f_{clk} = 100$ MHz, $f_{data} = 1$ MHz. With $t_r = 0.5$ ns the MTBF is about 2.2 s; with $t_r = 2$ ns it is about $2.4 \times 10^{13}$ s. The exponential is why giving the signal extra time works so well.

## Two-flip-flop synchronizer

```verilog
module sync2 (
    input  wire clk,       // destination clock
    input  wire async_in,
    output wire sync_out
);
    (* ASYNC_REG = "TRUE" *) reg [1:0] ff;   // vendor attribute (AMD/Xilinx)
    always @(posedge clk) ff <= {ff[0], async_in};
    assign sync_out = ff[1];
endmodule
```

The second flip-flop gives the first nearly a full clock period to settle. No logic goes between them.

## Pitfalls

- Using the first flip-flop's output anywhere.
- Fanning one asynchronous signal into two synchronizers, or into logic in several places: the copies can disagree for a cycle. Synchronize once.
- Synchronizing each bit of a bus separately, see [[clock-domain-crossing]].
- Expecting RTL (register-transfer level) simulation to show it. Ordinary simulation does not model metastability.
- Sending a pulse shorter than the destination clock period: it can be missed entirely.
- Thinking a synchronizer also debounces. It does not, see [[debouncing]].

## Related

[[setup-and-hold-time]] · [[clock-domain-crossing]] · [[flip-flops-and-latches]] · [[timing-constraints]] · [[debouncing]]

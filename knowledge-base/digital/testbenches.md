---
id: kb-testbenches
title: "Testbenches"
type: note
domain: digital
tags: [digital, verilog, testing, simulation]
difficulty: 2
status: draft
prerequisites: [kb-verilog-essentials]
next: []
verified: false
updated: 2026-12-23
aliases: [testbench, self-checking testbench, vvp, waveform]
sources: [tb-5-11-verilog-and-systemverilog]
---

# Testbenches

A testbench is simulation-only code that instantiates the design under test (DUT), drives its inputs and checks its outputs. A useful one is self-checking: it fails by itself with a nonzero exit, without anyone reading waveforms.

## Skeleton

```verilog
`timescale 1ns/1ps

module dff(input wire clk, input wire d, output reg q);
    always @(posedge clk) q <= d;
endmodule

module tb;
    reg  clk = 1'b0, d = 1'b0;
    wire q;
    integer i;

    dff dut (.clk(clk), .d(d), .q(q));

    always #5 clk = ~clk;                  // 10 ns period

    initial begin
        $dumpfile("tb.vcd");
        $dumpvars(0, tb);
        for (i = 0; i < 20; i = i + 1) begin
            @(negedge clk) d = $random;    // drive away from the sampling edge
            @(posedge clk) #1;
            if (q !== d) $fatal(1, "cycle %0d: q=%b d=%b", i, q, d);
        end
        $display("PASS");
        $finish;
    end

    initial #10000 $fatal(1, "timeout");
endmodule
```

Run: `iverilog -g2012 -Wall -o tb.out tb.v && vvp tb.out`. View `tb.vcd` (value change dump) in a waveform viewer such as GTKWave.

## What to cover

Reset, boundary values, back-to-back operations, idle gaps, illegal inputs, and for interfaces a reference model that predicts outputs independently of the DUT's logic.

## Pitfalls

- Comparing with `!=`: an `x` output makes the condition unknown and the check silently passes. Use `!==`.
- Driving inputs on the same edge the DUT samples, which races, see [[blocking-vs-nonblocking-assignments]].
- No timeout, so a hung handshake runs forever.
- A test that cannot fail. Break the DUT once and confirm the testbench catches it.
- Assuming RTL (register-transfer level) simulation covers timing or metastability, see [[synthesis-vs-simulation]].

## Related

[[verilog-essentials]] · [[synthesis-vs-simulation]] · [[firmware-testing-strategies]] · [[testing-pyramid]] · [[logic-analyzer-basics]]

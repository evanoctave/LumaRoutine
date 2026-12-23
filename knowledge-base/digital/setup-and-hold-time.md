---
id: kb-setup-and-hold-time
title: "Setup and hold time"
type: note
domain: digital
tags: [digital, timing]
difficulty: 3
status: draft
prerequisites: [kb-flip-flops-and-latches]
next: [kb-metastability]
verified: false
updated: 2026-12-23
aliases: [setup time, hold time, clock skew, slack, Fmax]
sources: [tb-5-07-digital-logic, tb-5-10-fpga-fundamentals]
---

# Setup and hold time

Setup time $t_{su}$ is how long data must be stable **before** the capturing clock edge; hold time $t_h$ is how long it must stay stable **after** it. Violating either can capture the wrong value or cause [[metastability]].

```text
              t_su   t_h
             |<--->|<->|
clk  ________________|‾‾‾‾‾‾‾‾
data XXXXXXX< stable      >XXXXX
```

## The two checks between flip-flops

Let $t_{cq}$ be clock-to-output delay, $t_{pd}$ / $t_{cd}$ the longest / shortest logic delay, and $t_{skew}$ = capture clock arrival minus launch clock arrival.

$$\text{setup: } T_{clk} \ge t_{cq,max} + t_{pd,max} + t_{su} - t_{skew}$$

$$\text{hold: } t_{cq,min} + t_{cd,min} \ge t_h + t_{skew}$$

**Slack** is the margin left over; negative slack means failure.

Worked numbers (illustrative, not from a device): $t_{cq}=0.5$, $t_{pd}=6.0$, $t_{su}=0.4$, $t_{skew}=0$ ns gives $T_{min}=6.9$ ns, so $f_{max} \approx 145$ MHz.

## Fixing violations

| Violation | Fixes |
|---|---|
| Setup | Lower clock rate, shorten logic, add a pipeline stage |
| Hold | Add delay on the short path, reduce skew (tools usually do this) |

The hold check has no $T_{clk}$ in it: **slowing the clock never fixes a hold violation.**

## At the board level

A microcontroller serial peripheral has the same requirement: data must meet the receiver's setup and hold around its sampling edge, using values from the datasheet. Trace delay and the sender's output delay both consume the budget, see [[spi-modes]].

## Pitfalls

- Using typical delays. Setup needs worst-case maxima; hold needs minima.
- Getting the skew sign backwards: late capture clock helps setup and hurts hold.
- Trusting "it works on my bench": timing margin changes with temperature, voltage and part.
- Running timing analysis without a declared clock, see [[timing-constraints]].

## Related

[[flip-flops-and-latches]] · [[metastability]] · [[timing-constraints]] · [[pipelining]] · [[signal-integrity-basics]]

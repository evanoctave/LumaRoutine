---
id: kb-transmission-lines-and-termination
title: Transmission Lines and Termination
type: note
domain: electronics
tags: [transmission-line, impedance, termination]
difficulty: 4
status: draft
prerequisites: [kb-signal-integrity-basics]
next: []
verified: false
updated: 2026-12-23
aliases: [characteristic impedance, reflections]
sources: [tb-5-09-signal-integrity]
---

# Transmission Lines and Termination

A wire behaves as a **transmission line** when a signal edge is short compared with the time it takes to travel along the wire. The two ends then do not see the same voltage at the same time, and any impedance mismatch reflects part of the edge back.

## Is it long enough to matter?

With one-way delay $t_d = l \cdot t_{pd}$, a common conservative rule is to treat the trace as a line when $t_d > t_r/6$ (some texts use $t_r/4$ or $t_r/2$; these are engineering thresholds, not physics). Propagation delay is $t_{pd} = \sqrt{\varepsilon_{eff}}/c$: roughly 6-7 ps/mm on FR-4 (the common glass-epoxy board material). With $t_r = 2$ ns and 6.9 ps/mm, the limit is about 48 mm.

## Formulas

Lossless characteristic impedance from inductance and capacitance per unit length: $Z_0 = \sqrt{L'/C'}$

Reflection coefficient at a load $Z_L$: $\Gamma = \dfrac{Z_L - Z_0}{Z_L + Z_0}$ (open end $+1$, short $-1$, matched $0$).

## Termination schemes

| Scheme | Circuit | Use | Cost |
|---|---|---|---|
| Series (source) | $R_s \approx Z_0 - R_{out}$ at the driver | Point-to-point, one receiver at the far end | Midpoints see a step, not a full edge |
| Parallel (end) | $Z_0$ across the line at the far end | Multi-drop buses | Static current |
| AC (RC) | Resistor plus capacitor in series at the far end | Cut static current | Data-pattern dependent |

Example: a 20 ohm driver into a 50 ohm trace wants about 30 ohm in series (33 ohm is a standard value).

| Interface | Impedance |
|---|---|
| Controller Area Network (CAN) bus | 120 ohm termination at **both** physical ends |
| RS-485 | typically 120 ohm at both ends, matching the cable |
| USB 2.0 pair | 90 ohm differential |
| 100BASE-TX Ethernet pair | 100 ohm differential |

## Pitfalls

- Terminating every node of a multi-drop bus, which overloads the drivers.
- Placing the series resistor at the receiver instead of the driver.
- Long stubs off a bus: each one is an unterminated branch.
- Specifying a trace width for 50 ohm without the fabricator's actual stackup.

## Related

- [[signal-integrity-basics]]
- [[pcb-stackup-and-layers]]
- [[can-bus]]
- [[rs-485]]
- [[usb-basics]]
- [[impedance-and-reactance]]

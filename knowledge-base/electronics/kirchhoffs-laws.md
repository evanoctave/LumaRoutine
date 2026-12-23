---
id: kb-kirchhoffs-laws
title: "Kirchhoff's current and voltage laws"
type: note
domain: electronics
tags: [electronics, dc, analysis]
difficulty: 1
status: draft
prerequisites: [kb-ohms-law-and-power]
next: [kb-thevenin-and-norton, kb-voltage-dividers]
verified: false
updated: 2026-12-23
aliases: [KCL, KVL, nodal analysis]
sources: [tb-5-01-circuit-analysis-dc]
---

# Kirchhoff's current and voltage laws

Kirchhoff's current law (KCL): the currents entering a node sum to the currents leaving it, because charge does not pile up there. Kirchhoff's voltage law (KVL): the voltage rises and drops around any closed loop sum to zero. Together with each part's own voltage-current relation they solve any lumped circuit.

## Formulas

$$\sum_{node} I = 0 \qquad \sum_{loop} V = 0$$

## Nodal analysis recipe

1. Pick a ground node (0 V).
2. Name the unknown node voltages.
3. At each unknown node, write "sum of currents leaving = 0", with each resistor current $(V_{this} - V_{other})/R$.
4. Solve, then sanity-check signs and magnitudes.

## Example

```
 10 V --[ 1k ]--+--[ 1k ]-- 5 V
                |
              [ 2k ]
                |
               GND
```

$$\frac{V-10}{1000} + \frac{V-5}{1000} + \frac{V}{2000} = 0 \;\Rightarrow\; V = 6\ \text{V}$$

Check: 4 mA flows in from the 10 V side, 1 mA leaves toward the 5 V side and 3 mA leaves through the 2 kΩ resistor.

Series resistors add: $R = R_1 + R_2$. Parallel resistors add as conductances: $1/R = 1/R_1 + 1/R_2$.

## Pitfalls

- Mixing sign conventions within one equation. Choose "leaving is positive" and keep it.
- Forgetting return current. Every current that leaves a supply comes back, through a ground trace or wire that has its own resistance and inductance; see [[grounding-and-return-paths]].
- Applying KVL with ideal wires when a changing magnetic field threads the loop, or when the circuit is large compared with the signal wavelength. The lumped model then fails; see [[transmission-lines-and-termination]].
- Calling two points "the same node" because they share a schematic label while the board joins them with a long thin trace carrying amperes.

Textbook: `tb-5-01-circuit-analysis-dc`.

## Related

- [[ohms-law-and-power]]
- [[thevenin-and-norton]]
- [[voltage-dividers]]
- [[grounding-and-return-paths]]
- [[sheet-electronics-formulas]]

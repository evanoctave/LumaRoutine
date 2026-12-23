---
id: kb-logic-gates
title: "Logic gates"
type: note
domain: digital
tags: [digital, logic, gates]
difficulty: 1
status: draft
prerequisites: [kb-boolean-algebra]
next: [kb-combinational-logic]
verified: false
updated: 2026-12-23
aliases: [NAND, NOR, XOR, truth table]
sources: [tb-5-07-digital-logic]
---

# Logic gates

A logic gate is a circuit whose output voltage represents a Boolean function of its input voltages. NAND (not-AND) and NOR (not-OR) are each universal: any logic function can be built from one of them alone.

## Truth table

| a b | AND | OR | NAND | NOR | XOR | XNOR |
|---|---|---|---|---|---|---|
| 0 0 | 0 | 0 | 1 | 1 | 0 | 1 |
| 0 1 | 0 | 1 | 1 | 0 | 1 | 0 |
| 1 0 | 0 | 1 | 1 | 0 | 1 | 0 |
| 1 1 | 1 | 1 | 0 | 0 | 0 | 1 |

XOR (exclusive OR) facts worth memorizing: $a \oplus 0 = a$, $a \oplus 1 = \overline{a}$, $a \oplus a = 0$. A chain of XORs computes parity, and XOR with a mask toggles bits.

## Electrical reality

- **Propagation delay** $t_{pd}$: longest time from an input change to a stable output. **Contamination delay** $t_{cd}$: shortest time before the output can start to change.
- **Thresholds:** inputs are read as 0 below $V_{IL}$ and as 1 above $V_{IH}$; between them the result is not defined. Check both per part, see [[logic-families-and-thresholds]].
- **Noise margins:** $NM_L = V_{IL} - V_{OL}$ and $NM_H = V_{OH} - V_{IH}$.
- **Outputs:** push-pull drives both levels; open-drain only pulls low and needs a resistor, see [[open-drain-vs-push-pull]].
- **Dynamic power** of complementary metal-oxide-semiconductor (CMOS) logic is approximately $P = \alpha C V^2 f$ (activity factor, capacitance, supply voltage, clock frequency).

## Pitfalls

- Leaving an unused CMOS input floating: it can sit between thresholds, oscillate and draw extra current. Tie it high or low.
- Connecting a 3.3 V output to a part whose $V_{IH}$ is a fraction of 5 V and assuming it reads as 1.
- Tying two push-pull outputs together. When they disagree there is contention and possibly damage.
- Feeding a slow or noisy edge into a plain input; use a Schmitt-trigger input, see [[comparators-and-hysteresis]].
- Omitting the decoupling capacitor on a logic chip, see [[decoupling-capacitors]].

## Related

[[boolean-algebra]] · [[combinational-logic]] · [[logic-families-and-thresholds]] · [[open-drain-vs-push-pull]] · [[level-shifting]]

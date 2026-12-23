---
id: kb-bench-power-supply-usage
title: Bench Power Supply Usage
type: note
domain: electronics
tags: [power-supply, current-limit, bring-up]
difficulty: 1
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [lab power supply]
sources: [tb-5-14-test-equipment-oscilloscopes-logic-analyzers, tb-5-15-hardware-troubleshooting-and-bring-up]
---

# Bench Power Supply Usage

A bench power supply gives an adjustable DC voltage with an adjustable **current limit**. It operates in constant voltage (CV) mode while the load draws less than the limit, and switches to constant current (CC) mode, lowering the voltage, when the load asks for more. The limit is what turns a wiring mistake into a warm part instead of smoke.

## Before connecting

1. With the load disconnected, set the voltage.
2. Set the current limit (some supplies require shorting the leads to set it; follow the manual).
3. Set the limit a little above the expected draw: expected current plus inrush margin.
4. Output off, connect, check polarity, output on, watch the display.

## Reading the result

| Observation | Likely meaning |
|---|---|
| CV, current near estimate | Normal |
| CC immediately, voltage near 0 | Short or reversed part; switch off, measure resistance |
| CC briefly at start | Capacitor charging (inrush) |
| Flickering between CV and CC, board resetting | Limit too low for current peaks |
| Current far below estimate | Something is not powered or not running |

## Lead drop

Leads and clips have resistance: $V_{drop} = I R$. At 2 A through 0.2 ohm the board sees 0.4 V less than the display. Measure at the board; use remote sense if the supply has it.

## Pitfalls

- Setting voltage with the board already connected.
- Leaving the limit at maximum.
- Assuming the displayed voltage is what reaches the load while in CC mode or through thin leads.
- Feeding a board from the supply and USB at once without knowing how the board combines them.
- Connecting outputs in series or to earth without checking the manual: isolation and limits differ between models.
- Using the output switch to study start-up behaviour without checking the supply's ramp and overshoot on a scope.

## Related

- [[design-for-test-and-bring-up]]
- [[power-budgeting]]
- [[reverse-polarity-protection]]
- [[brown-out-detection]]
- [[multimeter-usage]]
- [[procedure-debug-power-rail]]

---
id: kb-procedure-read-a-datasheet
title: "Procedure: read a datasheet"
type: procedure
domain: electronics
tags: [procedure, datasheet, documentation]
difficulty: 2
status: draft
prerequisites: []
next: [kb-procedure-read-a-reference-manual]
verified: false
updated: 2026-12-23
aliases: [datasheet reading]
sources: [tb-5-12-schematics-datasheets-component-selection]
---

# Procedure: read a datasheet

## When to use
Choosing a part, wiring it, or explaining why it misbehaves. A datasheet gives one part's electrical limits, pinout and timing.

## What you need
The datasheet for your exact part number (including package and suffix) from the manufacturer, the errata sheet, a notebook.

Safety: absolute maximum ratings are damage limits, not operating points.

## Decision path
```mermaid
flowchart TD
  A["Part and question"] --> B["Front page and block diagram"]
  B --> C{"Within absolute maximum?"}
  C -->|no| X["Choose another part or circuit"]
  C -->|yes| D["Recommended conditions"]
  D --> E{"Value guaranteed min or max?"}
  E -->|only typical| F["Add margin or measure"]
  E -->|yes| G["Pinout, timing, app circuit, errata"]
```

## Steps
1. **Confirm identity:** part number, suffix, revision date. Healthy: your package appears in the ordering table.
2. **Skim** the summary and block diagram to learn what it is; treat marketing numbers as headlines.
3. **Pin table:** name, type, reset state, alternate functions, voltage tolerance. Mark power, ground, enable, reset, boot and pins that must not float.
4. **Absolute maximum ratings:** every voltage, current and temperature you can apply, including during power-up.
5. **Recommended operating conditions:** design inside these.
6. **Electrical characteristics:** read the **test conditions** column (temperature, supply, load). Design to min/max; "typ" is not a promise. Check logic thresholds against the other chip: $V_{OH,min} > V_{IH,min}$ and $V_{OL,max} < V_{IL,max}$ ([[logic-families-and-thresholds]]).
7. **Timing:** for each parameter find which signal edge starts and ends it, and whether you or the part must guarantee it.
8. **Typical application circuit** and layout notes: copy capacitor types and values, then understand each.
9. **Power and thermal:** estimate $T_J = T_A + P\,\theta_{JA}$. Example: 0.5 W, 60 °C/W, 25 °C ambient gives 55 °C.
10. **Errata** and revision history.
11. **Write a half-page extract:** supply, limits, pins used, address or mode, key timing, traps.

## STM32 split
The datasheet (for STM32F446, DS10693) has pinout, alternate-function mapping and electrical values; register behaviour is in the reference manual RM0390 ([[procedure-read-a-reference-manual]]); core behaviour is in PM0214.

## Healthy result
You can answer: what voltage, how much current, which pins, what happens at reset, and which number you have not yet verified.

## Common dead ends
- Reading front to back before knowing your question.
- Trusting a module vendor's blog or library over the datasheet.

## Pitfalls
- Using another variant's pinout: same die, different package.
- Missing footnotes, which often carry the real condition.
- Reading a graph of typical behaviour as a limit.

## Related
[[reading-datasheets]], [[margin-and-derating]], [[reading-technical-documentation]], [[level-shifting]], [[error-propagation-and-tolerances]]

---
id: kb-logic-families-and-thresholds
title: Logic families and thresholds
type: note
domain: electronics
tags: [digital, logic-levels, cmos, ttl]
difficulty: 2
status: draft
prerequisites: []
next: [kb-level-shifting]
verified: false
updated: 2026-12-23
aliases: [logic levels, VIH and VIL, noise margin]
sources: [tb-5-07-digital-logic, tb-5-08-analog-digital-interfacing]
---

# Logic families and thresholds

A logic family defines which voltages count as 0 and 1. Two parts can be connected directly only if the driver's guaranteed output levels fall inside the receiver's guaranteed input ranges, and the voltage never exceeds what the input tolerates. CMOS means complementary metal-oxide-semiconductor; TTL means transistor-transistor logic.

## Essentials

| Symbol | Meaning |
|---|---|
| VOH min / VOL max | worst-case output high / low, at a stated load current |
| VIH min / VIL max | lowest voltage read as high / highest read as low |

$$NM_H = V_{OH,min} - V_{IH,min} \qquad NM_L = V_{IL,max} - V_{OL,max}$$

Both noise margins must be positive. Between VIL and VIH the result is undefined.

| Family | VIL max | VIH min |
|---|---|---|
| TTL and TTL-compatible inputs (for example 74HCT) | 0.8 V | 2.0 V |
| CMOS (for example 74HC), typical rule | $0.3\,V_{CC}$ | $0.7\,V_{CC}$ |

Classic TTL outputs guarantee VOL ≤ 0.4 V and VOH ≥ 2.4 V, giving 0.4 V margins.

A 3.3 V output into a 74HC input powered at 5 V needs $0.7 \times 5 = 3.5$ V: not guaranteed, even if it seems to work on the bench. A 74HCT input (2.0 V) is in specification. Exact figures for a microcontroller are in its datasheet; for the STM32F446 see the input/output (I/O) static characteristics in DS10693, including which pins are five-volt tolerant.

## Pitfalls

- Comparing supply voltages instead of VOH/VIH.
- Assuming "5 V tolerant" applies to every pin, in analog mode, or with the chip unpowered. Read the pin table and absolute maximum ratings.
- Driving an input of an unpowered chip: current flows through its protection diode and partly powers it.
- Leaving CMOS inputs floating, which gives random reads and extra current.
- Ignoring that VOH drops as load current rises.
- Feeding a slow edge into an input without a Schmitt trigger (an input with separate rising and falling thresholds).

## Related

- [[level-shifting]]
- [[logic-gates]]
- [[open-drain-vs-push-pull]]
- [[pull-up-pull-down-resistors]]
- [[comparators-and-hysteresis]]
- [[gpio-modes]]

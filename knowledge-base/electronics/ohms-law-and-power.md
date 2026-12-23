---
id: kb-ohms-law-and-power
title: "Ohm's law and electrical power"
type: note
domain: electronics
tags: [electronics, dc, power]
difficulty: 1
status: draft
prerequisites: []
next: [kb-kirchhoffs-laws, kb-voltage-dividers]
verified: false
updated: 2026-12-23
aliases: [Ohm's law, power dissipation]
sources: [tb-5-01-circuit-analysis-dc]
---

# Ohm's law and electrical power

Ohm's law says that the voltage across a resistor is proportional to the current through it. Voltage (V, volts) is a difference between two points, current (I, amperes) flows through a part, and resistance (R, ohms) links them. Power (P, watts) is the rate at which a part turns electrical energy into something else, usually heat.

## Formulas

$$V = IR \qquad P = VI = I^2R = \frac{V^2}{R}$$

$P = VI$ holds for any two-terminal part at an instant. $V = IR$ holds only for resistive (ohmic) parts, not for diodes, transistors or motors.

| Case (3.3 V rail) | Current | Power in resistor |
|---|---|---|
| 330 Ω directly across rail | 10 mA | 33 mW |
| 10 kΩ pull-up held low | 0.33 mA | 1.09 mW |
| 10 Ω directly across rail | 330 mA | 1.09 W |

Handy unit pairs: V / kΩ = mA, and V × mA = mW.

```c
#include <stdint.h>

/* Integer power in microwatts from millivolts and ohms (ohms must be non-zero). */
uint32_t resistor_power_uw(uint32_t mv, uint32_t ohms)
{
    return (uint32_t)(((uint64_t)mv * mv) / ohms);
}
```

For alternating current (AC), use root-mean-square (RMS) values: $P = V_{rms}^2/R$ for a resistor. A sine wave has $V_{rms} = V_{pk}/\sqrt{2}$.

## Pitfalls

- Using the supply voltage in $V^2/R$ when the resistor only sees part of it (for example after an LED's forward drop).
- Choosing a resistor whose power rating equals the computed power. Leave at least a factor of two, and more when hot or enclosed; see [[margin-and-derating]].
- Treating a general-purpose input/output (GPIO) pin as a power supply. Its current limit is in the microcontroller datasheet (DS10693 for the STM32F446RE).
- Forgetting that dissipation also matters in wires, connectors and regulators, not only in parts labelled "resistor".

Textbook: `tb-5-01-circuit-analysis-dc`.

## Related

- [[kirchhoffs-laws]]
- [[resistors-and-tolerances]]
- [[voltage-dividers]]
- [[power-budgeting]]
- [[margin-and-derating]]
- [[sheet-electronics-formulas]]

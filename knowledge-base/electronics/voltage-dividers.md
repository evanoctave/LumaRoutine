---
id: kb-voltage-dividers
title: "Voltage dividers"
type: note
domain: electronics
tags: [electronics, dc, resistors, adc]
difficulty: 1
status: draft
prerequisites: [kb-ohms-law-and-power]
next: [kb-thevenin-and-norton, kb-adc-front-ends]
verified: false
updated: 2026-12-23
aliases: [resistor divider, potential divider]
sources: [tb-5-01-circuit-analysis-dc, tb-5-08-analog-digital-interfacing]
---

# Voltage dividers

A voltage divider is two series resistors that produce a fixed fraction of the input voltage at their junction. It is used to scale signals into an analog-to-digital converter (ADC) range, to set reference and feedback voltages, and to read resistive sensors.

## Formula

```
 Vin --[ R1 ]--+-- Vout
               |
             [ R2 ]
               |
              GND
```

$$V_{out} = V_{in}\frac{R_2}{R_1+R_2} \qquad R_{out} = R_1 \parallel R_2 = \frac{R_1R_2}{R_1+R_2} \qquad I = \frac{V_{in}}{R_1+R_2}$$

The formula assumes nothing draws current from Vout. A load $R_L$ sits in parallel with $R_2$ and pulls the voltage down.

## Worked values

Measuring a 12 V rail with a 3.3 V ADC: $R_1 = 33$ kΩ, $R_2 = 10$ kΩ gives 2.79 V at 12 V, reaches 3.3 V at 14.19 V input, draws 0.279 mA and has $R_{out} = 7.67$ kΩ.

```c
#include <stdint.h>

/* Input voltage in mV from the measured divider output. r2 must be non-zero. */
uint32_t divider_input_mv(uint32_t vout_mv, uint32_t r1, uint32_t r2)
{
    return (uint32_t)(((uint64_t)vout_mv * ((uint64_t)r1 + r2)) / r2);
}
```

## Pitfalls

- Using a divider as a power supply. The output collapses when the load current changes; use a regulator ([[linear-voltage-regulators]]).
- High resistor values into an ADC. The sampling capacitor cannot charge in the sample time through a large source resistance; add a capacitor or buffer, or lengthen sampling time ([[adc-front-ends]]).
- Ignoring tolerance: two 1 % parts can give almost 2 % ratio error when $R_2 \ll R_1$ (about 1.5 % for the example above).
- Leaving a divider on a battery: it drains continuously.
- Assuming a divider protects the pin. If Vin can exceed the planned range, or is present while the microcontroller is unpowered, check injection current limits and add clamping ([[esd-protection]]).
- Using it on fast digital lines: $R_{out}$ with pin capacitance slows edges ([[level-shifting]]).

Textbook: `tb-5-01-circuit-analysis-dc`, `tb-5-08-analog-digital-interfacing`.

## Related

- [[thevenin-and-norton]]
- [[adc-front-ends]]
- [[level-shifting]]
- [[resistors-and-tolerances]]
- [[analog-sensor-interfaces]]
- [[adc-basics]]
- [[error-propagation-and-tolerances]]

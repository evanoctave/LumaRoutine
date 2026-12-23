---
id: kb-analog-sensor-interfaces
title: Analog sensor interfaces
type: note
domain: electronics
tags: [sensor, analog, adc]
difficulty: 3
status: draft
prerequisites: [kb-voltage-dividers, kb-adc-basics]
next: []
verified: false
updated: 2026-12-23
aliases: [sensor conditioning, thermistor interface]
sources: [tb-5-08-analog-digital-interfacing, tb-7-03-sensors-and-state-estimation]
---

# Analog sensor interfaces

An analog sensor reports a physical quantity as a voltage, current or resistance. Interfacing it means turning that into a voltage that uses a good part of the ADC (analog-to-digital converter) range, then converting counts back to units with a calibration.

## Essentials

| Sensor output | Usual interface |
|---|---|
| Resistance (thermistor, potentiometer, light-dependent resistor) | voltage divider |
| Small resistance change (strain gauge) | Wheatstone bridge plus instrumentation amplifier |
| Small voltage (thermocouple) | low-offset amplifier plus cold-junction compensation |
| 4 to 20 mA current loop | shunt resistor; 150 Ω gives 0.6 to 3.0 V |

A measurement is **ratiometric** when the sensor's excitation is also the ADC reference: supply variation then cancels.

A quarter bridge with a small change $\Delta R$ gives $V_{out} \approx V_{ex}\,\Delta R/(4R)$.

A negative temperature coefficient (NTC) thermistor follows approximately, in kelvin:

$$\frac1T = \frac1{T_0} + \frac1B\ln\frac{R}{R_0}$$

```c
#include <math.h>

/* NTC from pin to ground, r_fixed from the ADC reference to the pin.
 * ratio = raw / full_scale, strictly between 0 and 1. Returns deg C. */
double ntc_celsius(double ratio, double r_fixed,
                   double r0, double beta)
{
    double r = r_fixed * ratio / (1.0 - ratio);
    double inv_t = 1.0 / 298.15 + log(r / r0) / beta;
    return 1.0 / inv_t - 273.15;
}
```

Take $R_0$ (at 25 °C here) and $B$ from the thermistor datasheet.

## Pitfalls

- Not handling ratio 0 or 1 (shorted or open sensor) before the conversion; report a fault.
- Self-heating of a thermistor from too much excitation current.
- Sharing a sensor ground return with motor or LED current.
- Assuming linearity, or one $B$ value across a wide temperature range.
- Averaging to hide noise whose cause is wiring or an unfiltered supply.

## Related

- [[adc-front-ends]]
- [[voltage-dividers]]
- [[op-amp-configurations]]
- [[moving-average-and-exponential-filters]]
- [[lookup-tables-and-interpolation]]
- [[error-propagation-and-tolerances]]

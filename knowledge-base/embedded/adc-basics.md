---
id: kb-adc-basics
title: "ADC basics"
type: note
domain: embedded
tags: [embedded, adc, analog]
difficulty: 2
status: draft
prerequisites: [kb-gpio-modes]
next: [kb-adc-front-ends, kb-dma]
verified: false
updated: 2026-12-23
aliases: [analog-to-digital converter]
sources: [tb-4-07-adc-and-dac, tb-5-08-analog-digital-interfacing]
---

# ADC basics

An analog-to-digital converter (ADC) turns a voltage into an integer in proportion to a reference voltage. It samples the input onto a small capacitor, then converts; the STM32F446 uses a 12-bit successive-approximation converter.

## Essentials

$$\text{code} \approx \frac{V_{in}}{V_{ref}} \cdot 2^{N} \qquad V_{LSB} = \frac{V_{ref}}{2^{N}}$$

(LSB is least significant bit.) At 12 bits and 3.3 V, one step is about 0.806 mV; the largest code is 4095.

```c
#include <stdint.h>

uint32_t adc_to_millivolts(uint16_t code, uint32_t vref_mv)
{
    return ((uint32_t)code * vref_mv) / 4096u;
}
```

STM32F446 timing (RM0390): conversion time is the programmed sampling time (3 to 480 ADC clocks) plus 12 clocks at 12 bits. Check the datasheet for the maximum ADC clock at your supply voltage.

Ideal quantisation-limited signal-to-noise ratio is $6.02N + 1.76$ dB, about 74 dB at 12 bits. Real effective bits are fewer.

The sampling capacitor must charge through the source resistance. A high-impedance source (large divider) needs a longer sampling time, a capacitor at the pin for slow signals, or a buffer amplifier. The datasheet gives the formula and limits.

Sample at more than twice the highest frequency present, and remove higher frequencies with an analog filter **before** the converter.

## Pitfalls

- Assuming the reference is exactly 3.3 V. Measure it, or read the internal reference channel and its factory calibration value.
- Short sampling time with a high-resistance source: readings low or dependent on the previous channel.
- Leaving the pin out of analog mode.
- Input outside 0 to $V_{ref}$ with no protection.
- Averaging to hide noise that is really aliasing; software cannot undo it.
- Treating resolution as accuracy. Offset, gain and linearity errors remain.

## Related

- [[adc-front-ends]]
- [[analog-sensor-interfaces]]
- [[sampling-and-aliasing]]
- [[voltage-dividers]]
- [[dac-basics]]
- [[dma]]
- [[moving-average-and-exponential-filters]]

---
id: kb-adc-front-ends
title: ADC front ends
type: note
domain: electronics
tags: [adc, analog, sampling]
difficulty: 3
status: draft
prerequisites: [kb-adc-basics, kb-rc-circuits-and-time-constants]
next: [kb-analog-sensor-interfaces]
verified: false
updated: 2026-12-23
aliases: [analog front end, ADC input circuit]
sources: [tb-4-07-adc-and-dac, tb-5-08-analog-digital-interfacing]
---

# ADC front ends

An analog-to-digital converter (ADC) front end is the circuit between a signal and the converter pin. It scales the signal into the input range, limits fault current, filters out frequencies that would alias, and drives the sampling capacitor strongly enough to settle.

## Essentials

While sampling, the source charges an internal capacitor $C_{ADC}$ through $R_{source} + R_{ADC}$. To settle within half a least significant bit (LSB) for $N$ bits:

$$t_{sample} \ge (R_{source}+R_{ADC})\,C_{ADC}\,\ln 2^{N+1}$$

For 12 bits the logarithm is 9.0. With assumed 100 kΩ source, 6 kΩ internal and 7 pF: 6.7 µs, about 201 cycles at a 30 MHz ADC clock. STM32F4 sample-time settings are 3, 15, 28, 56, 84, 112, 144 or 480 cycles (RM0390), so 480. Take the real resistance and capacitance from DS10693.

Alternative: a large capacitor at the pin supplies the sampling charge. For the voltage dip to stay under half an LSB it must be about $2^{N+1} C_{ADC}$ (57 nF here), so use 100 nF. It recharges through the source, so this suits slow signals only.

An RC low-pass filter has $f_c = 1/(2\pi RC)$: 1 kΩ and 100 nF give 1.59 kHz.

One LSB at 12 bits and 3.3 V is 0.806 mV.

```c
#include <stdint.h>

/* 12-bit reading behind a divider (r_top to signal, r_bot to ground). */
uint32_t input_millivolts(uint16_t raw, uint32_t vref_mv,
                          uint32_t r_top, uint32_t r_bot)
{
    uint64_t pin_mv = ((uint64_t)raw * vref_mv + 2048u) / 4096u;
    return (uint32_t)(pin_mv * ((uint64_t)r_top + r_bot) / r_bot);
}
```

## Pitfalls

- A high-resistance divider with the shortest sample time: readings are low or depend on the previous channel.
- No anti-aliasing filter; software cannot remove aliased noise afterwards.
- Exceeding the reference or supply voltage at the pin during faults or power-off.
- Treating the supply used as reference as exactly 3.300 V.

## Related

- [[adc-basics]]
- [[sampling-and-aliasing]]
- [[passive-filters]]
- [[voltage-dividers]]
- [[op-amp-configurations]]
- [[analog-sensor-interfaces]]

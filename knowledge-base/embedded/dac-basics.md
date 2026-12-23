---
id: kb-dac-basics
title: "DAC basics"
type: note
domain: embedded
tags: [embedded, dac, analog]
difficulty: 2
status: draft
prerequisites: [kb-adc-basics]
next: [kb-op-amp-configurations]
verified: false
updated: 2026-12-23
aliases: [digital-to-analog converter]
sources: [tb-4-07-adc-and-dac]
---

# DAC basics

A digital-to-analog converter (DAC) produces a voltage proportional to an integer code. The output is a staircase that changes at each update.

## Essentials

STM32F446: two 12-bit channels on PA4 and PA5 (RM0390).

$$V_{out} = V_{ref} \cdot \frac{\text{code}}{4095}$$

```c
#include <stdint.h>

uint16_t dac_code_from_mv(uint32_t mv, uint32_t vref_mv)
{
    if (mv >= vref_mv) {
        return 4095u;
    }
    return (uint16_t)((mv * 4095u + vref_mv / 2u) / vref_mv);
}
```

For waveforms, let a timer trigger each update and let direct memory access (DMA) feed samples from a table, so timing does not depend on software. With a table of $L$ samples and update rate $f_s$:

$$f_{out} = f_s / L$$

The output buffer can be enabled to drive heavier loads (it then cannot swing fully to the rails) or disabled (rail-to-rail but high output impedance). Limits are in datasheet DS10693.

A reconstruction low-pass filter removes the steps and the images around multiples of $f_s$.

Parts without a DAC can approximate one with [[pwm|pulse-width modulation]] followed by a low-pass filter: cheaper, but slower and with ripple.

## Pitfalls

- Using the DAC as a power source. It cannot drive a speaker or motor; buffer it with an amplifier.
- Loading an unbuffered output and seeing the voltage sag.
- Expecting exactly 0 V or full scale with the buffer on.
- Updating samples from a software loop, which gives jitter that shows up as distortion.
- On the NUCLEO-F446RE, PA5 also drives the user LED, which loads DAC channel 2.

## Related

- [[adc-basics]]
- [[pwm]]
- [[dma]]
- [[op-amp-configurations]]
- [[passive-filters]]
- [[sampling-and-aliasing]]

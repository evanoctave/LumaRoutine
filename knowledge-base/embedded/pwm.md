---
id: kb-pwm
title: "PWM"
type: note
domain: embedded
tags: [embedded, timers, pwm]
difficulty: 2
status: draft
prerequisites: [kb-timers-and-counters]
next: [kb-dac-basics, kb-h-bridges]
verified: false
updated: 2026-12-23
aliases: [pulse-width modulation]
sources: [tb-4-06-timers-and-pwm]
---

# PWM

Pulse-width modulation (PWM) is a fixed-frequency square wave whose fraction of time high (the duty cycle) carries the information. A slow load averages it into an effective level.

## Essentials

```
CNT   /|  /|  /|      sawtooth 0..ARR
     / | / | / |
OUT  ‾‾|__‾‾|__‾‾|__   high while CNT < CCR
```

Edge-aligned, up-counting, PWM mode 1 on an STM32 timer (`ARR` auto-reload, `CCR` capture/compare register, `PSC` prescaler):

$$f_{PWM} = \frac{f_{timer}}{(PSC+1)(ARR+1)} \qquad D = \frac{CCR}{ARR+1}$$

Average output is $V_{avg} \approx D \cdot V_{high}$. Resolution is $\log_2(ARR+1)$ bits, so frequency and resolution trade off: a 90 MHz timer clock at 20 kHz gives 4500 steps, about 12.1 bits.

Centre-aligned mode counts up then down: $f_{PWM} = f_{timer} / (2 \cdot ARR \cdot (PSC+1))$.

| Load | Typical frequency choice |
|---|---|
| LED dimming | several hundred Hz or more |
| DC motor | often around 20 kHz, above hearing |
| Hobby servo | about 50 Hz, position set by pulse width (roughly 1-2 ms) |

Enable preload (`OCxPE`, `ARPE`) so new values take effect at the period boundary.

## Pitfalls

- Updating `CCR` without preload, causing one malformed period.
- Forgetting the channel output enable (`CCxE`), or `MOE` (main output enable) on advanced timers TIM1 and TIM8.
- `CCR = ARR` is not 100 %; use `ARR + 1` where the register width allows.
- Treating a servo signal as duty cycle instead of pulse width.
- Driving an inductive load without a flyback path, or directly from the pin.
- Expecting a clean analog voltage without a low-pass filter.

## Related

- [[timers-and-counters]]
- [[dac-basics]]
- [[servo-motors]]
- [[h-bridges]]
- [[flyback-diodes-and-inductive-loads]]
- [[passive-filters]]

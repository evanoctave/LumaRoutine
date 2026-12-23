---
id: kb-input-capture
title: "Input capture"
type: note
domain: embedded
tags: [embedded, timers, measurement]
difficulty: 3
status: draft
prerequisites: [kb-timers-and-counters]
next: [kb-encoders-and-odometry]
verified: false
updated: 2026-12-23
aliases: [timestamping edges]
sources: [tb-4-06-timers-and-pwm]
---

# Input capture

Input capture makes a timer copy its counter into a capture register at the instant an edge arrives on a pin. The timestamp is taken by hardware, so software latency does not add jitter.

## Essentials

With timer tick frequency $f_{tick}$ and two successive same-edge captures:

$$T = \frac{(c_2 - c_1) \bmod 2^{n}}{f_{tick}} \qquad f = 1/T$$

where $n$ is the counter width. Capturing rising then falling edges gives pulse width.

```c
#include <stdint.h>

/* Valid while the true period is shorter than 65536 ticks. */
uint16_t period_ticks(uint16_t previous, uint16_t current)
{
    return (uint16_t)(current - previous);
}
```

A 16-bit counter at 1 MHz wraps every 65.536 ms, so without counting overflows the lowest measurable frequency is about 15.3 Hz. Use a 32-bit timer (TIM2 or TIM5 on the STM32F446), a slower tick, or count update events.

Quantisation error is about one tick. For high input frequencies, count edges over a fixed window instead of timing one period.

## Pitfalls

- Missing a wrap and reporting a much higher frequency.
- Extending the counter in software and mishandling an overflow that is pending at the same moment as a capture: decide from the captured value whether it happened before or after the wrap.
- Reading the capture register too late, so the next edge overwrites it. Check the overcapture flag, or use direct memory access (DMA).
- No input filtering on a noisy signal: glitches become short periods.
- No timeout: a stopped signal leaves the last frequency on display forever.
- Feeding a signal above the pin's voltage rating.

## Related

- [[timers-and-counters]]
- [[encoders-and-odometry]]
- [[dma]]
- [[logic-analyzer-basics]]
- [[level-shifting]]

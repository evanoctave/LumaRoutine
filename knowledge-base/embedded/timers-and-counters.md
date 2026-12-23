---
id: kb-timers-and-counters
title: "Timers and counters"
type: note
domain: embedded
tags: [embedded, timers]
difficulty: 2
status: draft
prerequisites: [kb-memory-mapped-io]
next: [kb-pwm, kb-input-capture]
verified: false
updated: 2026-12-23
aliases: [hardware timer]
sources: [tb-4-06-timers-and-pwm]
---

# Timers and counters

A hardware timer is a counter advanced by a clock, independent of the processor. With an internal clock it measures time; with an external signal it counts events.

## Essentials

On STM32 the prescaler (`PSC`) divides the input clock by `PSC + 1`; the counter (`CNT`) runs from 0 to the auto-reload value (`ARR`) and then raises an update event.

$$f_{update} = \frac{f_{timer}}{(PSC+1)(ARR+1)}$$

Example with the reset-default 16 MHz internal oscillator: `PSC = 15999`, `ARR = 999` gives 1 kHz ticks and a 1 Hz update.

STM32F446 facts (RM0390): TIM2 and TIM5 are 32-bit, the other timers 16-bit. When an APB (Advanced Peripheral Bus) prescaler is not 1, the timers on that bus are clocked at a multiple of the bus clock (twice by default), so check the clock tree.

Elapsed time with a free-running counter stays correct across one wrap if the subtraction is done in the counter's width:

```c
#include <stdbool.h>
#include <stdint.h>

bool expired16(uint16_t now, uint16_t start, uint16_t timeout)
{
    return (uint16_t)(now - start) >= timeout;
}
```

## Pitfalls

- Forgetting the `+ 1` in both divisors.
- Using the APB bus frequency instead of the timer clock: off by a factor of two.
- Writing `PSC` and expecting an immediate change. It is loaded at the next update event.
- Comparing `now >= start + timeout`, which fails at wraparound.
- Omitting the `(uint16_t)` cast: integer promotion makes the difference negative after a wrap.
- Not clearing `UIF` (update interrupt flag) in the handler.
- Halting in the debugger while the timer keeps running, unless the debug freeze bit is set.

## Related

- [[pwm]]
- [[input-capture]]
- [[clock-trees-and-plls]]
- [[snippet-millis-timeout-wraparound]]
- [[integer-promotion]]
- [[watchdog-timers]]
- [[software-timers]]

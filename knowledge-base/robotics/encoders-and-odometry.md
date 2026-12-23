---
id: kb-encoders-and-odometry
title: "Encoders and odometry"
type: note
domain: robotics
tags: [encoders, odometry, sensors]
difficulty: 2
status: draft
prerequisites: []
next: [kb-differential-drive-kinematics]
verified: false
updated: 2026-12-23
aliases: [quadrature encoder, wheel odometry]
sources: [tb-7-03-sensors-and-state-estimation, tb-4-06-timers-and-pwm]
---

# Encoders and odometry

An incremental encoder emits pulses as a shaft turns. A **quadrature** encoder has two channels, A and B, 90 degrees out of phase, so their order gives direction. **Odometry** integrates wheel counts into an estimate of robot pose.

```
forward:  A __|‾‾‾|___|‾‾‾|__      (A leads B)
          B ____|‾‾‾|___|‾‾‾|
(A,B):    00 -> 10 -> 11 -> 01 -> 00
```

Counting every edge of both channels (x4 decoding) gives 4 counts per encoder cycle. Distance per count for wheel diameter $D$, encoder cycles per motor revolution $P$ and gear ratio $G$:

$$d = \frac{\pi D}{4 P G}$$

Example (illustrative values): $D = 65$ mm, $P = 11$, $G = 30$ gives 1320 counts per wheel revolution and $d \approx 0.155$ mm.

Use a timer's hardware encoder interface where possible: on the STM32F446, timers such as TIM2 to TIM5 count quadrature with no interrupt per edge (select the mode in the `SMS` field of `TIMx_SMCR`, see RM0390). Read the counter periodically and take a wrapping difference:

```c
#include <stdint.h>

/* Valid while the true movement between calls is under 32768 counts. */
int32_t encoder_delta(uint16_t now, uint16_t *prev)
{
    int16_t d = (int16_t)(uint16_t)(now - *prev);
    *prev = now;
    return d;
}
```

(Converting an out-of-range value to `int16_t` is implementation-defined before C23; GCC wraps.)

**Velocity quantisation.** At 1320 counts/rev sampled at 1 kHz, one count per sample equals 0.758 rev/s (about 45 rpm). At low speed, time the interval between edges instead, or filter.

## Pitfalls

- Subtracting raw counter values in a wider type, producing a huge jump at wrap.
- Contact bounce or motor noise on the channels; open-collector outputs without pull-ups.
- Feeding 5 V encoder outputs into pins that are not 5 V tolerant.
- Trusting odometry over long runs: wheel slip, diameter and track-width errors accumulate without bound.
- Confusing cycles per revolution with counts per revolution (factor of 4).

## Related

- [[differential-drive-kinematics]]
- [[input-capture]]
- [[timers-and-counters]]
- [[sensor-fusion-overview]]
- [[pull-up-pull-down-resistors]]

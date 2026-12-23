---
id: kb-servo-motors
title: "Servo motors"
type: note
domain: robotics
tags: [motor, servo, pwm]
difficulty: 1
status: draft
prerequisites: [kb-pwm]
next: []
verified: false
updated: 2026-12-23
aliases: [hobby servo, RC servo]
sources: [tb-7-02-motors-actuators-and-drivers, tb-4-06-timers-and-pwm]
---

# Servo motors

A servo is a motor with a position sensor and a built-in or external closed loop. A **radio-control (RC) hobby servo** packages a DC motor, gearbox, potentiometer and controller; you send it a target angle as a pulse width. An **industrial servo** is a motor, encoder and separate drive.

Hobby servo signal (typical values; the real range is in the servo's datasheet):

```
      |<-1.5 ms->|                          (mid position)
  ____|‾‾‾‾‾‾‾‾‾‾|______________________|‾‾‾‾
      |<------------ about 20 ms (50 Hz) ------>|
```

| Pulse | Position |
|---|---|
| about 1.0 ms | one end |
| about 1.5 ms | centre |
| about 2.0 ms | other end |

Many servos accept a wider range, but driving past the mechanical stop stalls the motor. Find the limits gently.

**Timer setup idea:** make one timer tick equal 1 µs, then period register = 20000 − 1 and compare value = pulse width in µs. On an STM32F446 still on its 16 MHz reset clock, a prescaler register value of 15 gives the 1 µs tick; recompute after changing the clock tree.

```c
#include <stdint.h>

/* deg in [0, 180]; min_us and max_us measured for this particular servo. */
uint32_t servo_pulse_us(uint32_t deg, uint32_t min_us, uint32_t max_us)
{
    if (deg > 180u) deg = 180u;
    return min_us + (max_us - min_us) * deg / 180u;
}
```

A "continuous rotation" servo has the position feedback removed: the pulse width commands speed and direction instead.

The servo gives no position back over a standard three-wire connection. If the controller needs to know whether it arrived, add a sensor.

## Pitfalls

- Powering servos from the microcontroller board's regulator. Stall and start currents cause resets; use a separate supply with a **common ground**.
- Treating duty cycle percent as the command; the pulse width is what matters.
- Leaving a servo straining against an obstacle until it overheats.
- Commanding large jumps on a heavy linkage instead of ramping.

## Related

- [[pwm]]
- [[timers-and-counters]]
- [[clock-trees-and-plls]]
- [[dc-motor-model]]
- [[power-budgeting]]
- [[stepper-motors]]

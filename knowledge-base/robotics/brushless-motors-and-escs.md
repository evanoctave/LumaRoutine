---
id: kb-brushless-motors-and-escs
title: "Brushless motors and ESCs"
type: note
domain: robotics
tags: [motor, bldc, esc]
difficulty: 3
status: draft
prerequisites: [kb-dc-motor-model]
next: []
verified: false
updated: 2026-12-23
aliases: [BLDC, PMSM, field-oriented control]
sources: [tb-7-02-motors-actuators-and-drivers]
---

# Brushless motors and ESCs

A brushless DC (BLDC) motor has permanent magnets on the rotor and three stator phases. Electronics switch the phases according to rotor position (commutation). An **electronic speed controller (ESC)** is the three-phase inverter (three half-bridges) plus the microcontroller that does this.

$$f_{electrical} = p \cdot f_{mechanical}, \qquad p = \text{pole pairs}$$

| Commutation | Rotor sensing | Behaviour |
|---|---|---|
| Six-step (trapezoidal) | Hall sensors or back-EMF | simple; torque ripple |
| Sinusoidal | Hall or encoder | smoother, quieter |
| Field-oriented control (FOC) | encoder, or a current-based observer | regulates torque-producing current directly; needs phase current sensing |

With Hall sensors spaced 120 electrical degrees, six of the eight 3-bit codes are valid; 000 and 111 indicate a fault or broken wire. Which switch pair each code selects depends on motor and sensor wiring, so take it from the motor documentation or measure it.

```c
#include <stdbool.h>
#include <stdint.h>

bool hall_code_valid(uint8_t abc)
{
    return abc >= 1u && abc <= 6u;
}
```

**Sensorless** drives read back-EMF on the undriven phase. Back-EMF vanishes near standstill, so they start open loop and are weak at very low speed.

ESC command inputs include RC-style pulse width, digital protocols such as DShot, and buses such as CAN (Controller Area Network). Many ESCs must be **armed** by holding zero throttle before they respond.

## Pitfalls

- Both transistors of one half-bridge on together (shoot-through). Insert dead time; advanced timers generate it in hardware.
- Exceeding the ESC current rating, especially on start and reversal.
- Testing with a propeller fitted. Remove it.
- Long battery leads without enough bulk capacitance, causing voltage spikes at the ESC.
- Wrong pole-pair count, so reported speed is off by a constant factor.

## Related

- [[dc-motor-model]]
- [[h-bridges]]
- [[pwm]]
- [[mosfet-as-a-switch]]
- [[can-bus]]
- [[encoders-and-odometry]]

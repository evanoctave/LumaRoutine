---
id: kb-control-loops-overview
title: "Control loops overview"
type: note
domain: robotics
tags: [control, feedback]
difficulty: 1
status: draft
prerequisites: []
next: [kb-pid-control]
verified: false
updated: 2026-12-23
aliases: [open loop, closed loop, feedback loop]
sources: [tb-7-01-feedback-control-and-pid]
---

# Control loops overview

A control loop repeatedly drives a physical quantity (speed, position, temperature, current) toward a target. **Open loop** computes the actuator command from the target alone. **Closed loop** (feedback) measures the result and corrects using the error $e = r - y$, where $r$ is the reference (setpoint) and $y$ the measurement.

```
           +------------ feedforward -----------+
           |                                    v
 r --+--> (-) --e--> [controller] --u--> (+) --> [plant] --+--> y
     |      ^                                              |
     |      +------------------ [sensor] <----------------+
```

The **plant** is what you control (motor plus load). For controller $C(s)$, plant $G(s)$ and an ideal sensor:

$$T = \frac{y}{r} = \frac{CG}{1+CG} \qquad S = \frac{e}{r} = \frac{1}{1+CG}$$

Large loop gain $CG$ makes $S$ small: good tracking and disturbance rejection. But delay and plant lag turn high gain into oscillation, and sensor noise passes through $T$.

| Approach | Needs | Handles disturbances | Typical use |
|---|---|---|---|
| Open loop | a predictable plant | no | stepper positioning, LED brightness |
| Feedback | a sensor | yes, after the error appears | speed, position, temperature |
| Feedforward plus feedback | a model and a sensor | best | motion control |

**Cascade control** nests loops: position commands velocity, velocity commands current. Each inner loop must be clearly faster than the one around it (a factor of 5 to 10 in bandwidth is a common rule of thumb).

**Bang-bang** control switches fully on or off, with hysteresis to avoid chatter. It is enough for many thermostats.

## Pitfalls

- Sign error: positive feedback drives the actuator to its limit. Verify the sensor sign and actuator sign open loop first.
- Closing a loop on a sensor that is slow, noisy or quantised, then blaming the gains.
- Ignoring saturation: every real actuator has limits (see anti-windup).
- No safe state when the sensor disconnects. A frozen measurement looks like a persistent error.

## Related

- [[pid-control]]
- [[feedforward-control]]
- [[discrete-time-control]]
- [[real-time-control-loop-design]]
- [[transfer-functions]]
- [[comparators-and-hysteresis]]

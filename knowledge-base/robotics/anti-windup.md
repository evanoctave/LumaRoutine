---
id: kb-anti-windup
title: "Integrator anti-windup"
type: note
domain: robotics
tags: [control, pid, saturation]
difficulty: 3
status: draft
prerequisites: [kb-pid-control]
next: []
verified: false
updated: 2026-12-23
aliases: [integrator windup, back-calculation]
sources: [tb-7-01-feedback-control-and-pid]
---

# Integrator anti-windup

Windup happens when the actuator is at its limit but the integrator keeps accumulating error. The stored value must later be unwound by error of the opposite sign, so the output stays pinned long after the measurement has reached the setpoint: large overshoot and slow recovery.

Anti-windup stops or bleeds the integrator while the output is saturated.

| Scheme | Rule | Note |
|---|---|---|
| Clamping the integrator | limit $I$ to a fixed range | easy; range is a guess |
| Conditional integration | do not integrate if saturated and $e$ pushes further in | no extra tuning |
| Back-calculation | $\dot I = K_i e + (u_{sat} - u)/T_t$ | smooth; $T_t$ sets how fast it bleeds |

Common starting choices for the tracking time are $T_t = T_i$, or $\sqrt{T_i T_d}$ for a full PID.

Conditional integration for a PI loop:

```c
typedef struct { float kp, ki, integ, lo, hi; } pi_ctl;

float pi_step(pi_ctl *c, float e, float ff, float dt)
{
    float candidate = c->integ + c->ki * e * dt;
    float u = ff + c->kp * e + candidate;

    if (u > c->hi) {
        u = c->hi;
        if (e < 0.0f) c->integ = candidate; /* still allow unwinding */
    } else if (u < c->lo) {
        u = c->lo;
        if (e > 0.0f) c->integ = candidate;
    } else {
        c->integ = candidate;
    }
    return u;
}
```

The limits must be the real ones, including every clamp downstream: current limit in the motor driver, duty-cycle limit, slew limiter. If an inner loop saturates, the outer loop has to know, or it winds up anyway.

## Pitfalls

- Computing the limit before adding feedforward.
- Integrating while the output is disabled (emergency stop, driver fault, mode switch), then lurching on re-enable.
- Testing only with small steps, which never saturate.
- A stalled motor: without a timeout or current limit, anti-windup protects the maths but not the hardware.

## Related

- [[pid-control]]
- [[pid-tuning]]
- [[feedforward-control]]
- [[h-bridges]]
- [[snippet-saturating-add]]

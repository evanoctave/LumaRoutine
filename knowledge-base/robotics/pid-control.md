---
id: kb-pid-control
title: "PID control"
type: note
domain: robotics
tags: [control, pid]
difficulty: 2
status: draft
prerequisites: [kb-control-loops-overview]
next: [kb-pid-tuning, kb-anti-windup]
verified: false
updated: 2026-12-23
aliases: [proportional integral derivative]
sources: [tb-7-01-feedback-control-and-pid]
---

# PID control

A PID (proportional, integral, derivative) controller sums three reactions to the error $e = r - y$: its present value, its accumulated past and its rate of change.

$$u(t) = K_p e(t) + K_i \int_0^t e(\tau)\,d\tau + K_d \frac{de(t)}{dt}$$

The "standard" form is $u = K_p\left(e + \frac{1}{T_i}\int e\,dt + T_d \dot e\right)$, so $K_i = K_p/T_i$ and $K_d = K_p T_d$.

| Term | Effect of raising it | Cost |
|---|---|---|
| P | faster response, smaller steady-state error | overshoot, oscillation |
| I | removes steady-state error from constant disturbances | slower settling, windup |
| D | adds damping | amplifies measurement noise |

A discrete version with the derivative taken on the measurement (no spike on setpoint steps), a low-pass on that derivative and a clamped integrator:

```c
typedef struct {
    float kp, ki, kd;       /* parallel form */
    float tau_d;            /* derivative filter time constant, s */
    float out_min, out_max;
    float integ, d, y_prev; /* state; set y_prev to the first measurement */
} pid_ctl;

static float clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

float pid_step(pid_ctl *c, float r, float y, float dt)
{
    float e = r - y;
    float d_raw = -(y - c->y_prev) / dt;
    c->d += dt / (c->tau_d + dt) * (d_raw - c->d);
    c->y_prev = y;
    c->integ = clampf(c->integ + c->ki * e * dt, c->out_min, c->out_max);
    return clampf(c->kp * e + c->integ + c->kd * c->d, c->out_min, c->out_max);
}
```

Storing the integrator already multiplied by $K_i$ lets you change $K_i$ at run time without a jump in output.

## Pitfalls

- `dt` assumed constant while the loop period actually varies.
- Units: gains tuned for one sample rate are wrong at another if $dt$ is folded into them.
- Raw derivative of a quantised encoder or noisy sensor produces a buzzing actuator.
- Clamping only the output, so the integrator grows without limit.
- Not resetting state when re-enabling the controller.
- Using D to fix an oscillation caused by loop delay; remove the delay first.

## Related

- [[pid-tuning]]
- [[anti-windup]]
- [[feedforward-control]]
- [[discrete-time-control]]
- [[moving-average-and-exponential-filters]]
- [[snippet-iir-low-pass]]

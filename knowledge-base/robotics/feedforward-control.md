---
id: kb-feedforward-control
title: "Feedforward control"
type: note
domain: robotics
tags: [control, feedforward]
difficulty: 2
status: draft
prerequisites: [kb-control-loops-overview]
next: [kb-system-identification-basics]
verified: false
updated: 2026-12-23
aliases: [FF, model-based feedforward]
sources: [tb-7-01-feedback-control-and-pid]
---

# Feedforward control

Feedforward computes the actuator command you expect to need from the reference and a plant model, without waiting for an error. Feedback then only corrects what the model got wrong.

$$u = u_{ff}(r, \dot r, \ddot r) + u_{fb}(r - y)$$

For a motor-driven axis, with velocity reference $\omega$ and acceleration reference $\alpha$:

$$u_{ff} = k_S\,\mathrm{sgn}(\omega) + k_V\,\omega + k_A\,\alpha \; (+\, k_G \cos\theta \text{ for an arm})$$

| Constant | Models | How to estimate |
|---|---|---|
| $k_S$ | static and Coulomb friction | command that just starts motion |
| $k_V$ | back-EMF and viscous friction | slope of steady speed against command |
| $k_A$ | inertia | extra command during a known acceleration |
| $k_G$ | gravity, $\theta$ measured from horizontal | command needed to hold the arm level |

```c
typedef struct { float ks, kv, ka; } ff_gains;

float ff_command(const ff_gains *g, float w_ref, float a_ref)
{
    float s = (w_ref > 0.0f) ? 1.0f : ((w_ref < 0.0f) ? -1.0f : 0.0f);
    return g->ks * s + g->kv * w_ref + g->ka * a_ref;
}
```

Feedforward does not change closed-loop stability, because it does not depend on the measurement. It does need a smooth reference: generate a motion profile (for example trapezoidal velocity) so $\dot r$ and $\ddot r$ are finite and within what the actuator can deliver.

If the command is a duty cycle, scale by supply voltage: $duty = u_{volts}/V_{supply}$, so the constants stay valid as a battery drains.

## Pitfalls

- Differentiating a noisy setpoint to get $\ddot r$; take it from the profile generator.
- Overestimating $k_S$, which makes the axis chatter around zero speed.
- Letting the PID integrator do the job of $k_V$, so it lags on every ramp.
- Forgetting that feedforward plus feedback must be saturated as a sum.

## Related

- [[pid-control]]
- [[dc-motor-model]]
- [[system-identification-basics]]
- [[anti-windup]]
- [[pwm]]

---
id: kb-discrete-time-control
title: "Discrete-time control"
type: note
domain: robotics
tags: [control, sampling, discretisation]
difficulty: 3
status: draft
prerequisites: [kb-pid-control]
next: [kb-real-time-control-loop-design]
verified: false
updated: 2026-12-23
aliases: [digital control, discretization]
sources: [tb-7-01-feedback-control-and-pid]
---

# Discrete-time control

A digital controller samples the measurement every $T$ seconds, computes, and holds the output until the next sample (zero-order hold, ZOH). Sampling and holding add delay and change which gains are stable.

| Method | Substitute for $s$ | Note |
|---|---|---|
| Forward Euler | $\dfrac{z-1}{T}$ | simple; can turn a stable design unstable |
| Backward Euler | $\dfrac{z-1}{Tz}$ | keeps stable poles stable; adds damping |
| Tustin (bilinear) | $\dfrac{2}{T}\dfrac{z-1}{z+1}$ | keeps stability; warps frequencies near Nyquist |

A discrete system is stable when every pole lies inside the unit circle, $|z| < 1$. For $\dot x = -a x$ with $a>0$, forward Euler gives $x_{k+1} = (1 - aT)x_k$, stable only if $T < 2/a$, and oscillating in sign once $T > 1/a$.

For a first-order plant $\dot y = (K u - y)/\tau$ with $u$ held constant over the period, the exact ZOH model is

$$y_{k+1} = a\,y_k + K(1-a)\,u_k, \qquad a = e^{-T/\tau}$$

**Delay budget.** The ZOH alone acts like about $T/2$ of delay. Add computation time, sensor filtering and actuator lag. A delay $t_d$ costs phase $\omega_c t_d$ radians at the crossover frequency $\omega_c$. Example: $\omega_c = 2\pi \cdot 10$ rad/s and $t_d = 5$ ms costs 18 degrees of phase margin.

**Choosing $T$.** A common rule of thumb is a sample rate 10 to 30 times the closed-loop bandwidth. Faster is not free: differentiating quantised signals over a tiny $T$ is noisy, and small integrator increments can vanish in `float` or fixed point.

## Pitfalls

- Porting gains to a new loop rate when they already contain $dt$.
- No anti-alias filter: content above $1/(2T)$ folds down into the control band.
- Writing the output at a variable point in the period; the delay then varies.
- Integrator stored in an integer type that truncates $K_i e T$ to zero.

## Related

- [[sampling-and-aliasing]]
- [[pid-control]]
- [[real-time-control-loop-design]]
- [[numerical-integration]]
- [[fixed-point-arithmetic]]
- [[digital-filters-fir-iir]]

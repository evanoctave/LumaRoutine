---
id: kb-complementary-filter
title: "Complementary filter"
type: note
domain: robotics
tags: [filter, imu, estimation]
difficulty: 2
status: draft
prerequisites: [kb-imu-basics]
next: [kb-kalman-filter-intuition]
verified: false
updated: 2026-12-23
aliases: [tilt filter]
sources: [tb-7-03-sensors-and-state-estimation]
---

# Complementary filter

A complementary filter blends two measurements of the same quantity whose errors live at different frequencies: a high-pass of the integrated gyroscope (good short term) plus a low-pass of the accelerometer angle (good long term). The two weights sum to one, so the true signal passes unchanged.

$$\hat\theta_k = \alpha\,(\hat\theta_{k-1} + \omega_k\,\Delta t) + (1-\alpha)\,\theta_{acc,k}, \qquad \alpha = \frac{\tau}{\tau + \Delta t}$$

$\tau$ is the crossover time constant. Example: $\tau = 0.5$ s and $\Delta t = 10$ ms give $\alpha \approx 0.980$.

```c
typedef struct { float angle, tau; } comp_filter;

float comp_update(comp_filter *f, float gyro_rate, float acc_angle, float dt)
{
    float alpha = f->tau / (f->tau + dt);
    f->angle = alpha * (f->angle + gyro_rate * dt) + (1.0f - alpha) * acc_angle;
    return f->angle;
}
```

Initialise `angle` from the accelerometer so it does not crawl up from zero.

| Larger $\tau$ | Smaller $\tau$ |
|---|---|
| less accelerometer noise and motion error | faster correction |
| more error from gyro bias | follows vibration and linear acceleration |

A constant gyro bias $b$ leaves a steady angle error of $b\tau$: 1 °/s with $\tau = 0.5$ s gives 0.5°. Estimate the bias at start-up, or add an integral correction on the error.

It needs a few multiplications and one tuning knob. Use a Kalman filter when you need estimated bias, uncertainty, or several sensors with changing quality.

## Pitfalls

- Hard-coding $\alpha$ and then changing the loop rate, which silently changes $\tau$.
- Blending across the ±180° wrap: blend the wrapped difference instead.
- Signs or axes of gyro and accelerometer angle disagreeing. Plot both separately first.
- Trusting the accelerometer during hard acceleration; gate it when $|a|$ is far from $1g$.

## Related

- [[imu-basics]]
- [[kalman-filter-intuition]]
- [[sensor-fusion-overview]]
- [[moving-average-and-exponential-filters]]
- [[snippet-iir-low-pass]]

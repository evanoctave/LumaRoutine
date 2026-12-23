---
id: kb-kalman-filter-intuition
title: "Kalman filter intuition"
type: note
domain: robotics
tags: [kalman, estimation, filter]
difficulty: 4
status: draft
prerequisites: [kb-complementary-filter]
next: [kb-sensor-fusion-overview]
verified: false
updated: 2026-12-23
aliases: [KF, EKF]
sources: [tb-7-03-sensors-and-state-estimation]
---

# Kalman filter intuition

A Kalman filter keeps an estimate **and its uncertainty**. It predicts both forward with a model, then corrects with each measurement, weighting by which is less uncertain. It is the optimal linear estimator when the model is linear and the noises are zero-mean, white, with known covariances; optimal in the full minimum-variance sense when they are also Gaussian.

**Scalar case** (state $x$, variance $P$, process noise $Q$, measurement noise $R$):

```c
typedef struct { float x, p, q, r; } kf1;

void kf1_predict(kf1 *k, float delta) /* delta: modelled change this step */
{
    k->x += delta;
    k->p += k->q;
}

void kf1_update(kf1 *k, float z)
{
    float gain = k->p / (k->p + k->r);
    k->x += gain * (z - k->x);
    k->p *= 1.0f - gain;
}
```

The gain lies between 0 (ignore the sensor) and 1 (believe it completely).

**Matrix form**

| Step | Equations |
|---|---|
| Predict | $\hat x^- = F\hat x + Bu$, $\;P^- = FPF^T + Q$ |
| Update | $y = z - H\hat x^-$, $\;S = HP^-H^T + R$, $\;K = P^-H^TS^{-1}$ |
| | $\hat x = \hat x^- + Ky$, $\;P = (I - KH)P^-$ |

With constant $F, H, Q, R$ the gain converges to a constant (under the usual observability conditions). A fixed-gain tilt filter is then very close to a complementary filter.

**Tuning:** $R$ can be measured from a stationary sensor log (variance). $Q$ expresses how much you distrust the model; raise it if the estimate lags, lower it if it is noisy.

For nonlinear models, the extended Kalman filter (EKF) linearises with Jacobians at the current estimate, and loses the optimality guarantee.

## Pitfalls

- A quantity no sensor can observe (yaw from accelerometer only) keeps growing variance, however clever the filter.
- Mistaking a small $P$ for truth: it only reflects the assumed model and noise.
- Feeding the same information twice as if independent.
- Ignoring unmodelled bias; add it as a state.
- In single precision, $P$ can lose symmetry; symmetrise it or use the Joseph form update.
- No outlier check: reject measurements whose innovation $y$ is implausible relative to $S$.

## Related

- [[complementary-filter]]
- [[sensor-fusion-overview]]
- [[imu-basics]]
- [[statistics-for-measurements]]
- [[linear-algebra-essentials]]
- [[error-propagation-and-tolerances]]

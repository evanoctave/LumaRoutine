---
id: kb-system-identification-basics
title: "System identification basics"
type: note
domain: robotics
tags: [modelling, identification, control]
difficulty: 3
status: draft
prerequisites: [kb-dc-motor-model]
next: [kb-pid-tuning]
verified: false
updated: 2026-12-23
aliases: [step response, plant model fitting]
sources: [tb-7-01-feedback-control-and-pid]
---

# System identification basics

System identification builds a plant model from measured input and output instead of from first principles. For many motors and thermal systems, a first-order model with delay is enough:

$$G(s) = \frac{K e^{-Ls}}{\tau s + 1}$$

**Step test.** From steady state, step the input by $\Delta u$ and log $y$ at a fixed rate.

- Gain $K = \Delta y / \Delta u$ (final changes).
- Let $t_{28}$ and $t_{63}$ be the times to reach 28.3 % and 63.2 % of $\Delta y$. Then $\tau = 1.5\,(t_{63} - t_{28})$ and $L = t_{63} - \tau$.

**Least squares.** With no significant delay, fit $y_{k+1} = a\,y_k + b\,u_k$, then $\tau = -T/\ln a$ and $K = b/(1-a)$.

```c
#include <stdbool.h>
#include <stddef.h>

bool fit_first_order(const float *y, const float *u, size_t n, float *a, float *b)
{
    float yy = 0, uu = 0, yu = 0, ny = 0, nu = 0;
    for (size_t k = 0; k + 1 < n; k++) {
        yy += y[k] * y[k];  uu += u[k] * u[k];  yu += y[k] * u[k];
        ny += y[k + 1] * y[k];  nu += y[k + 1] * u[k];
    }
    float det = yy * uu - yu * yu;
    if (det == 0.0f) return false;
    *a = (ny * uu - nu * yu) / det;
    *b = (nu * yy - ny * yu) / det;
    return true;
}
```

Subtract any constant offsets first. Run long fits on the host in `double`.

**Excitation.** Use steps of several sizes, both directions, or a pseudo-random binary input. A constant input at steady state says nothing about dynamics.

**Validate** on data not used for fitting, by simulating from the inputs alone rather than one step ahead.

## Pitfalls

- Saturation, dead zone or friction in the data; the linear model then fits none of it well.
- Measurement noise in $y_k$ biases the simple least-squares estimate of $a$.
- Data collected in closed loop, where input correlates with noise.
- Sampling too fast relative to $\tau$, so $a$ is near 1 and $\tau$ is very sensitive to error.
- Supply voltage changing between runs.

## Related

- [[dc-motor-model]]
- [[pid-tuning]]
- [[feedforward-control]]
- [[discrete-time-control]]
- [[transfer-functions]]
- [[statistics-for-measurements]]

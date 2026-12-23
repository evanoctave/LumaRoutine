---
id: kb-dc-motor-model
title: "DC motor model"
type: note
domain: robotics
tags: [motor, modelling]
difficulty: 3
status: draft
prerequisites: []
next: [kb-system-identification-basics, kb-pid-control]
verified: false
updated: 2026-12-23
aliases: [brushed DC motor, back-EMF, Kt, Ke]
sources: [tb-7-02-motors-actuators-and-drivers]
---

# DC motor model

A brushed direct-current (DC) motor is a winding (resistance $R$, inductance $L$) in series with a voltage source proportional to speed (back electromotive force, back-EMF), producing torque proportional to current.

$$V = R i + L\frac{di}{dt} + K_e \omega \qquad \tau = K_t i \qquad J\dot\omega = K_t i - b\omega - \tau_{load}$$

In SI units (V·s/rad and N·m/A) $K_e = K_t$. A speed constant $K_v$ quoted in rpm per volt gives $K_t \approx 9.55/K_v$.

**Steady state:**

$$\omega = \frac{K_t V - R\,\tau_{load}}{R b + K_t K_e}$$

| Condition | Speed | Current |
|---|---|---|
| Stall ($\omega = 0$) | zero | $i = V/R$, the maximum from rest |
| No load | near $V/K_e$ | small, friction only |
| Reversing at speed | changing | up to about $(V + K_e\omega)/R$ |

**Time constants:** electrical $\tau_e = L/R$; mechanical $\tau_m \approx RJ/(K_t K_e)$ (friction neglected). Usually $\tau_e \ll \tau_m$, so for speed control the motor looks first order:

$$\frac{\Omega(s)}{V(s)} \approx \frac{1/K_e}{\tau_m s + 1}$$

Driven by pulse-width modulation (PWM) through an H-bridge, the average voltage is roughly duty times supply, provided the PWM period is short compared with $\tau_e$. PWM near or above 20 kHz is inaudible but raises switching loss.

Gear ratio $G$ multiplies torque (times efficiency), divides speed, and reflects load inertia to the motor as $J_{load}/G^2$.

## Pitfalls

- Sizing the driver and supply for running current instead of stall current.
- No path for inductive current: use an H-bridge or driver with body or flyback diodes.
- Regeneration during braking raising the supply rail above ratings.
- Powering motor and microcontroller from one unfiltered rail, causing brown-out resets.
- Measuring $R$ at a single rotor position, or forgetting it rises as the winding heats.

## Related

- [[h-bridges]]
- [[flyback-diodes-and-inductive-loads]]
- [[pwm]]
- [[brown-out-detection]]
- [[feedforward-control]]
- [[system-identification-basics]]
- [[brushless-motors-and-escs]]

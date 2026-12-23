---
id: kb-pid-tuning
title: "PID tuning"
type: note
domain: robotics
tags: [control, pid, tuning]
difficulty: 3
status: draft
prerequisites: [kb-pid-control]
next: [kb-feedforward-control]
verified: false
updated: 2026-12-23
aliases: [Ziegler-Nichols, gain tuning]
sources: [tb-7-01-feedback-control-and-pid]
---

# PID tuning

Tuning is choosing gains so the closed loop is fast enough, damped enough and tolerant of plant changes. Do it from logged data (reference, measurement, output), not from how the motor sounds.

**Before touching gains:** confirm signs, fix the sample period, set output limits, make sure you can stop the machine.

**Manual sequence**

1. Set $K_i = K_d = 0$. Add feedforward if you have it.
2. Raise $K_p$ on small setpoint steps until overshoot or ringing appears, then back off.
3. Add $K_d$ if more damping is needed (mostly position loops).
4. Add $K_i$ until the steady-state error disappears quickly enough.
5. Repeat with a load disturbance and with large steps that saturate the actuator.

**Ziegler-Nichols ultimate-cycle method:** with P only, find the gain $K_u$ giving sustained oscillation, and its period $T_u$.

| Controller | $K_p$ | $T_i$ | $T_d$ |
|---|---|---|---|
| P | $0.5K_u$ | | |
| PI | $0.45K_u$ | $T_u/1.2$ | |
| PID | $0.6K_u$ | $T_u/2$ | $T_u/8$ |

These give an aggressive starting point with large overshoot, not a finished tune. Do not force oscillation on a machine that can hurt someone or itself; identify a model instead.

**Symptom table**

| Symptom | Likely change |
|---|---|
| Slow, never quite arrives | more $K_p$, then more $K_i$ |
| Fast oscillation | less $K_p$ or $K_d$; check delay and noise |
| Slow overshoot and long tail | less $K_i$; check windup |
| Output jitters at rest | less $K_d$, more filtering |
| Good small steps, bad large steps | saturation: fix anti-windup or ramp the setpoint |

## Pitfalls

- Tuning unloaded or on a stand, then running on the ground with far more inertia and friction.
- Tuning with a full battery only: actuator gain scales with supply voltage unless compensated.
- Changing several gains at once.
- Tuning an outer loop before the inner loop is finished.

## Related

- [[pid-control]]
- [[system-identification-basics]]
- [[anti-windup]]
- [[bode-plots]]
- [[real-time-control-loop-design]]

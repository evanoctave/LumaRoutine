---
id: kb-stepper-motors
title: "Stepper motors"
type: note
domain: robotics
tags: [motor, stepper]
difficulty: 2
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [microstepping, step and direction]
sources: [tb-7-02-motors-actuators-and-drivers]
---

# Stepper motors

A stepper motor moves in fixed angular increments as its winding currents are switched in sequence. It can be positioned open loop by counting steps, as long as the load never exceeds the available torque. A common hybrid stepper has a 1.8 degree step, 200 full steps per revolution.

**Bipolar** motors have two windings (4 wires) and need two H-bridges. **Unipolar** motors (5 or 6 wires) have centre taps and can use simple low-side switches.

| Drive mode | Steps per rev (1.8 degree motor) | Note |
|---|---|---|
| Full step | 200 | most ripple and resonance |
| Half step | 400 | smoother; torque alternates unless current is shaped |
| 1/16 microstep | 3200 | phase currents follow sine and cosine |

Microstepping improves smoothness more than accuracy: the incremental torque from one microstep of $1/N$ full step is $\tau_{hold}\sin(90^\circ/N)$, about 10 % of holding torque for $N = 16$, so friction can swallow several microsteps before the shaft moves.

Driver modules usually take STEP and DIR signals and regulate winding current by chopping. Set the current limit from the motor's rated phase current, using the formula in **that driver's datasheet**.

Step rate from speed, with $n$ microsteps per full step:

$$f_{step} = \frac{\text{rpm}}{60}\cdot 200 \cdot n$$

At 300 rpm and 1/16 stepping this is 16 kHz, a job for a timer, not a software delay loop.

**Speed and torque.** Winding inductance and back-EMF limit how fast current can change, so torque falls as speed rises. A higher supply voltage with current chopping extends the usable range. Ramp the step rate (acceleration profile); jumping straight to a high rate stalls the rotor.

## Pitfalls

- Losing steps silently. Add a homing switch or encoder if position matters.
- Connecting or disconnecting motor wires while the driver is powered, which can destroy it.
- Current limit left at the factory setting.
- Mixing up the winding pairs (check continuity with a meter).
- Expecting a cool motor: full current flows even at standstill unless reduced.

## Related

- [[h-bridges]]
- [[timers-and-counters]]
- [[servo-motors]]
- [[encoders-and-odometry]]
- [[multimeter-usage]]
- [[reading-datasheets]]

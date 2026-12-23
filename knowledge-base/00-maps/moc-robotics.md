---
id: kb-moc-robotics
title: "Map of content: Robotics and control"
type: moc
domain: robotics
tags: [robotics, control, moc]
difficulty: 1
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [Robotics map, control map]
sources: [tb-7-01-feedback-control-and-pid, tb-7-02-motors-actuators-and-drivers, tb-7-03-sensors-and-state-estimation, tb-7-04-robot-software-architecture-and-ros2]
---

# Map of content: Robotics and control

Start at [[HOME]] for other disciplines. This map covers every note in the vault's `robotics/` directory.

## Suggested reading order

Loop concepts and PID, then motors and encoders, then sampling and timing, then modelling and tuning, and last sensing and estimation:

[[control-loops-overview]], [[pid-control]], [[dc-motor-model]], [[encoders-and-odometry]], [[discrete-time-control]], [[anti-windup]], [[real-time-control-loop-design]], [[system-identification-basics]], [[pid-tuning]], [[feedforward-control]], then the sensing section.

## Control

- [[control-loops-overview]]: open this when deciding between open loop, feedback and feedforward.
- [[pid-control]]: open this when writing or reading a PID controller.
- [[pid-tuning]]: open this when the loop oscillates, crawls or overshoots.
- [[feedforward-control]]: open this when tracking lags on ramps.
- [[anti-windup]]: open this when large steps overshoot badly after saturation.
- [[discrete-time-control]]: open this when choosing a loop rate or discretising a design.
- [[real-time-control-loop-design]]: open this when structuring loop firmware or chasing jitter.
- [[system-identification-basics]]: open this when you need a plant model from logged data.

## Motors and actuators

- [[dc-motor-model]]: open this when sizing a driver or predicting speed and current.
- [[brushless-motors-and-escs]]: open this when working with three-phase motors.
- [[stepper-motors]]: open this when a stepper loses steps or runs hot.
- [[servo-motors]]: open this when commanding a hobby servo.

## Motion and geometry

- [[encoders-and-odometry]]: open this when reading quadrature counts or computing wheel speed.
- [[differential-drive-kinematics]]: open this when converting between wheel speeds and robot motion.
- [[coordinate-frames-and-transforms]]: open this when a vector points the wrong way or frames need chaining.

## Sensing and estimation

- [[imu-basics]]: open this when bringing up an accelerometer or gyroscope.
- [[complementary-filter]]: open this when you need a cheap tilt estimate.
- [[kalman-filter-intuition]]: open this when you need uncertainty-weighted estimation.
- [[sensor-fusion-overview]]: open this when choosing how to combine sensors.

## Textbook chapters

- `tb-7-01-feedback-control-and-pid`
- `tb-7-02-motors-actuators-and-drivers`
- `tb-7-03-sensors-and-state-estimation`
- `tb-7-04-robot-software-architecture-and-ros2`
- `tb-4-06-timers-and-pwm` for pulse generation and encoder timing

## Reference sheets, procedures and snippets

- Sheets: [[sheet-electronics-formulas]], [[sheet-si-prefixes-and-units]], [[sheet-serial-protocol-comparison]]
- Procedures: [[procedure-debug-timing-jitter]], [[procedure-debug-i2c-bus]], [[procedure-debug-spi-bus]], [[procedure-debug-can-bus]], [[procedure-debug-power-rail]], [[procedure-measure-with-oscilloscope]]
- Snippets: [[snippet-iir-low-pass]], [[snippet-moving-average]], [[snippet-saturating-add]], [[snippet-fixed-point-multiply]], [[snippet-lookup-table-interpolation]]

## Neighbouring maps

[[moc-math]], [[moc-electronics]], [[moc-embedded]], [[moc-rtos]]. Glossary: [[glossary-control-and-robotics]].

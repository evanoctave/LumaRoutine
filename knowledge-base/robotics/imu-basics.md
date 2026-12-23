---
id: kb-imu-basics
title: "IMU basics"
type: note
domain: robotics
tags: [imu, sensors]
difficulty: 2
status: draft
prerequisites: []
next: [kb-complementary-filter, kb-kalman-filter-intuition]
verified: false
updated: 2026-12-23
aliases: [accelerometer, gyroscope, magnetometer]
sources: [tb-7-03-sensors-and-state-estimation, tb-4-12-i2c]
---

# IMU basics

An inertial measurement unit (IMU) combines a 3-axis **accelerometer** and 3-axis **gyroscope**, sometimes with a **magnetometer**, usually read over I2C or SPI (Serial Peripheral Interface).

| Sensor | Measures | Good for | Fails when |
|---|---|---|---|
| Accelerometer | specific force (acceleration minus gravity) | tilt reference when not accelerating | vibration, manoeuvres |
| Gyroscope | angular rate | short-term rotation | bias integrates into drift |
| Magnetometer | magnetic field vector | heading reference | nearby iron, motors, current |

At rest and level, an accelerometer with z up reads about $+1g$ on z (check your part's sign convention). In a frame with x forward, y left, z up and z-y-x Euler angles:

$$\phi_{roll} = \mathrm{atan2}(a_y, a_z) \qquad \theta_{pitch} = \mathrm{atan2}\left(-a_x, \sqrt{a_y^2 + a_z^2}\right)$$

Here positive pitch is rotation about the left-pointing y axis, so nose down. Yaw cannot be found from gravity.

**Gyro drift:** a constant bias of 0.5 °/s becomes 30° of angle error after 60 s of integration.

**Calibration**

- Gyro bias: average while motionless at start-up; reject the run if the variance shows movement. Bias moves with temperature.
- Accelerometer: offset and scale per axis from six static orientations.
- Magnetometer: hard-iron offset and soft-iron scaling, done in the final enclosure.

**Raw to units:** value = raw / sensitivity, where the sensitivity (counts per g or per °/s) depends on the configured full-scale range and is listed in that part's datasheet.

## Pitfalls

- Assembling a 16-bit sample with the wrong byte order or losing the sign.
- Reading the high and low bytes in separate transactions, mixing two samples; use a burst read.
- Changing the range register without changing the scale factor.
- Mixing degrees and radians.
- Forgetting the chip's axes may not match the robot's axes.
- Clipping from too small a range under impacts, or aliasing motor vibration.

## Related

- [[complementary-filter]]
- [[kalman-filter-intuition]]
- [[coordinate-frames-and-transforms]]
- [[i2c]]
- [[spi]]
- [[procedure-debug-i2c-bus]]
- [[sampling-and-aliasing]]

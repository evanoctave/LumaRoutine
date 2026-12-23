---
id: kb-sensor-fusion-overview
title: "Sensor fusion overview"
type: note
domain: robotics
tags: [fusion, estimation]
difficulty: 3
status: draft
prerequisites: [kb-imu-basics, kb-encoders-and-odometry]
next: []
verified: false
updated: 2026-12-23
aliases: [state estimation]
sources: [tb-7-03-sensors-and-state-estimation]
---

# Sensor fusion overview

Sensor fusion combines measurements with different error behaviour into one estimate that is better than any of them alone. The usual pairing is a fast sensor that drifts with a slow sensor that does not.

| Estimate | Predict with | Correct with |
|---|---|---|
| Tilt (roll, pitch) | gyroscope | accelerometer gravity direction |
| Heading | gyroscope or wheel odometry | magnetometer, camera, lidar |
| Planar position | wheel odometry | GNSS (satellite positioning), beacons, map matching |
| Altitude | accelerometer | barometer, range finder |

| Method | Use when |
|---|---|
| Selection or gating | one sensor is valid at a time |
| Weighted average | independent readings of the same static value |
| Complementary filter | two sources with separable frequency content |
| Kalman or extended Kalman filter | several states, uncertainty matters |
| Factor-graph optimisation | mapping and localisation on a capable computer |

For two independent unbiased measurements with variances $\sigma_1^2, \sigma_2^2$, the minimum-variance combination is inverse-variance weighting:

$$\hat x = \frac{x_1/\sigma_1^2 + x_2/\sigma_2^2}{1/\sigma_1^2 + 1/\sigma_2^2}, \qquad \frac{1}{\sigma^2} = \frac{1}{\sigma_1^2} + \frac{1}{\sigma_2^2}$$

**Engineering checklist**

1. Put every measurement in a common frame and unit.
2. Timestamp at acquisition, not at processing.
3. Calibrate first; a filter does not remove unmodelled bias.
4. Decide what happens on stale, missing or impossible data.
5. Log raw inputs so the filter can be replayed offline on a laptop.

## Pitfalls

- Averaging in a faulty sensor instead of rejecting it.
- Assuming independence when both readings share a source (same vibration, same clock, same supply noise).
- Averaging angles numerically: 359° and 1° do not average to 180°.
- Latency mismatch: correcting the current state with an old measurement.
- Adding sensors before characterising the ones you have.

## Related

- [[complementary-filter]]
- [[kalman-filter-intuition]]
- [[imu-basics]]
- [[encoders-and-odometry]]
- [[coordinate-frames-and-transforms]]
- [[statistics-for-measurements]]
- [[analog-sensor-interfaces]]

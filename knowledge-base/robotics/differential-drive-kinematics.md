---
id: kb-differential-drive-kinematics
title: "Differential-drive kinematics"
type: note
domain: robotics
tags: [kinematics, mobile-robot]
difficulty: 2
status: draft
prerequisites: [kb-encoders-and-odometry]
next: [kb-coordinate-frames-and-transforms]
verified: false
updated: 2026-12-23
aliases: [unicycle model, skid steer]
sources: [tb-7-03-sensors-and-state-estimation, tb-7-04-robot-software-architecture-and-ros2]
---

# Differential-drive kinematics

A differential-drive robot has two independently driven wheels on a common axis. Equal speeds drive straight; unequal speeds turn. It cannot move sideways (a nonholonomic constraint).

With wheel linear speeds $v_L, v_R$ and track width $W$ (distance between wheel contact points):

$$v = \frac{v_R + v_L}{2} \qquad \omega = \frac{v_R - v_L}{W}$$

$$v_R = v + \frac{\omega W}{2} \qquad v_L = v - \frac{\omega W}{2}$$

$$\dot x = v\cos\theta \qquad \dot y = v\sin\theta \qquad \dot\theta = \omega$$

$\omega > 0$ is counter-clockwise seen from above. Turn radius about the instantaneous centre of rotation is $v/\omega$.

Odometry update from the distances each wheel travelled in one period, using the mid-step heading:

```c
#include <math.h>

typedef struct { float x, y, th; } pose2d;

void odom_update(pose2d *p, float dl, float dr, float track)
{
    float ds = 0.5f * (dr + dl);
    float dth = (dr - dl) / track;
    float mid = p->th + 0.5f * dth;
    p->x += ds * cosf(mid);
    p->y += ds * sinf(mid);
    p->th = atan2f(sinf(p->th + dth), cosf(p->th + dth));
}
```

**Saturation:** if either wheel command exceeds its limit, scale **both** by the same factor. Clipping only one changes the curvature of the path.

**Calibration:** drive a long straight line to find the effective wheel diameter; spin many full turns in place to find the effective track width. The effective value often differs from the ruler measurement, especially with skid steering.

## Pitfalls

- Swapped left and right, or one motor's sign not mirrored.
- Degrees passed to `cosf`.
- Heading left unwrapped or compared by plain subtraction.
- Slow, irregular odometry updates during fast turns.
- Believing $x, y$ after minutes without an external correction.

## Related

- [[encoders-and-odometry]]
- [[coordinate-frames-and-transforms]]
- [[sensor-fusion-overview]]
- [[pid-control]]
- [[numerical-integration]]

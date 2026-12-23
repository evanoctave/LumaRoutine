---
id: kb-coordinate-frames-and-transforms
title: "Coordinate frames and transforms"
type: note
domain: robotics
tags: [frames, transforms, rotation]
difficulty: 3
status: draft
prerequisites: []
next: [kb-sensor-fusion-overview]
verified: false
updated: 2026-12-23
aliases: [rigid body transform, homogeneous transform, quaternion]
sources: [tb-7-03-sensors-and-state-estimation, tb-7-04-robot-software-architecture-and-ros2]
---

# Coordinate frames and transforms

A coordinate frame is an origin and three axes attached to something: the world, the robot body, a sensor. A rigid transform $T_{AB}$ converts coordinates of a point from frame B into frame A: rotate by $R_{AB}$, then translate by $p_{AB}$ (the origin of B expressed in A).

$$x_A = R_{AB}\,x_B + p_{AB}, \qquad T_{AB} = \begin{bmatrix} R_{AB} & p_{AB} \\ 0 & 1 \end{bmatrix}$$

Chaining cancels adjacent subscripts, and order matters:

$$T_{AC} = T_{AB}\,T_{BC} \qquad T_{AB}^{-1} = T_{BA} = \begin{bmatrix} R^T & -R^T p \\ 0 & 1 \end{bmatrix}$$

Planar case:

```c
#include <math.h>

typedef struct { float x, y, th; } tf2d; /* pose of child in parent */

tf2d tf2d_compose(tf2d ab, tf2d bc)
{
    float c = cosf(ab.th), s = sinf(ab.th);
    tf2d ac = { ab.x + c * bc.x - s * bc.y,
                ab.y + s * bc.x + c * bc.y,
                atan2f(sinf(ab.th + bc.th), cosf(ab.th + bc.th)) };
    return ac;
}
```

| 3-D rotation form | Numbers | Note |
|---|---|---|
| Euler angles | 3 | readable; order must be stated; singular (gimbal lock) |
| Rotation matrix | 9 | direct to apply; drifts from orthogonality |
| Unit quaternion | 4 | compact, no singularity; renormalise; $q$ and $-q$ are the same rotation |

Common robot convention (REP 103, the ROS units and coordinate conventions document): right-handed, x forward, y left, z up, SI units and radians. Aerospace work often uses north-east-down instead.

## Pitfalls

- Unnamed "rotation" variables. Name them `R_world_body` so direction is visible.
- Applying translation before rotation.
- Rotating a velocity or direction vector with the translation added.
- Quaternion component order ($wxyz$ versus $xyzw$) differing between libraries.
- Forgetting a sensor's mounting transform.
- Using a transform from a different timestamp than the measurement.

## Related

- [[linear-algebra-essentials]]
- [[differential-drive-kinematics]]
- [[imu-basics]]
- [[sensor-fusion-overview]]
- [[time-synchronization]]

---
id: tb-scopes-part-7
title: "Chapter scopes: Part 7, Robotics and control"
type: doc
domain: meta
tags: [textbook, planning, scope, robotics, control]
updated: 2026-12-23
---

# Chapter scopes: Part 7, Robotics and control

The contract the authors of Part 7 write from. `docs/CONVENTIONS.md` governs layout, schemas and
code standards; this file fixes what each chapter teaches, what it builds and where it stops.

## Rules shared by the four chapters

- **One thread.** 7.01 closes a loop on a slow plant; 7.02 supplies the actuator that saturates; 7.03
  supplies the measurement with noise, bias and gaps; 7.04 puts all three into one program and shows
  that delay between parts can defeat a correct controller. Refer back by chapter id, do not re-teach.
- **Mathematics the reader has.** Calculus I-III, mechanics and E&M. Do not assume a differential
  equations, linear algebra, probability or signals course: solve the first-order equation once in full,
  define eigenvalue-like terms ("roots of the characteristic polynomial") where first used, write 2x2
  matrix products out by component, and define mean, variance and covariance in 7.03.
- **Tools.** Host C11 (C++20 in 7.04) with gcc and clang, ngspice 42, arm-none-eabi-gcc with QEMU,
  Python standard library for checks. matplotlib and scipy are absent, and numpy is present here but is
  not an allowed dependency. Plots are CSV files plus a small stdlib script that writes SVG or ASCII;
  commit the figure together with the script that made it.
- **Planning numbers.** Figures marked (plan) come from throwaway prototypes run by the planner on
  2026-12-23 (Python 3.13, ngspice 42). They show the example is feasible and has the right size of
  effect. They are not chapter output: the author pastes the output of the chapter's own code and
  explains any large difference.
- **Simulation honesty.** Every plant, motor, sensor and robot here is a model with invented,
  labelled "illustrative" parameters. State what each model leaves out. No chapter says a loop, driver
  or filter "works" beyond "in this simulation".
- **Already elsewhere in the repository.** The `robotics-control` template deliberately leaves PID to
  the reader, `hw-lab-12-dc-motor-control` is the bench motor lab, `hw-lab-08-i2c-imu` reads a real
  inertial sensor and `hw-lab-10-sensor-integration-and-calibration` calibrates one. Link to them when
  they exist; do not duplicate them.
- **References.** `docs.ros.org` and robotics publishers are not on the allowed URL list, so cite those
  by title only.

### tb-7-01-feedback-control-and-pid

- **Worked example for the whole chapter: a heater block with a temperature sensor.** One 0-100 %
  heater, gain 200 °C at full power, time constant 80 s, dead time 4 s, ambient 25 °C, controller
  period 0.5 s. It is slow enough to reason about by hand, the actuator saturates at both ends, and it
  cannot cool. Grow one controller through on-off, P, PI and PID, each version motivated by a measured
  failure of the one before. Do not use a motor: that is 7.02.
- Open loop against feedback: vocabulary (plant, setpoint, error, control output, disturbance, sensor
  noise) on one Mermaid block diagram. Run open loop, then drop the ambient temperature mid-run, and let
  the uncorrected error be the reason for feedback. Then on-off control with hysteresis: limit cycle, why
  dead time makes it overshoot both ways, and when on-off is the right engineering choice.
- Derive the plant: energy balance to $\tau \dot y = -(y-T_a) + K u$, solve it in full, read $\tau$ from
  the 63 % point, then derive the exact discrete update $y_{k+1} = a y_k + b u_k$ with
  $a = e^{-\Delta t/\tau}$. Identify $K$, $\tau$ and dead time from a recorded step response of the model.
- Derive P control without dead time: closed-loop time constant $\tau/(1+KK_p)$ and remaining error
  $1/(1+KK_p)$ of the step. Check the prediction against the run (plan: setpoint 100 °C settles at
  75.0 °C for $K_p = 0.01$ and 93.2 °C for $K_p = 0.05$). Derive why integral action removes the offset
  (a steady state requires zero error), and obtain the second-order equation for PI on this plant,
  giving $\omega_n$ and $\zeta$ in terms of the gains.
- **Why gain is limited, the core derivation.** In discrete time, P on the plant without delay has the
  single root $a - bK_p$, so it is stable only for $K_p < (1+a)/b$; with one sample of extra delay the
  polynomial $z^2 - az + bK_p$ gives $K_p < 1/b$, half as much (plan: 1.60 against 0.80 per °C). Then find
  the limit with the full 4 s dead time by experiment (plan: about 0.15 per °C, oscillation period about
  17 s). Message: delay, not order, is what destroys margin, and sampling is a delay. Show gain margin and
  delay margin as measurements on the simulation.
- Derivative action: what it predicts, why differentiating noise is destructive (derive the
  amplification as $\sqrt2\,\sigma/\Delta t$ and measure it), first-order derivative filter, derivative on
  measurement to avoid setpoint kick. State plainly that many industrial loops run as PI, and show this
  plant where D buys little.
- **Saturation and windup, shown and not just named.** Setpoint step 25 to 100 °C with PI: overshoot to
  about 132 °C without protection (plan). Compare conditional integration (plan: no overshoot) and
  back-calculation (plan: about 107 °C with tracking time equal to $T_i$) on the same run, plot integrator
  state next to output, and explain what each choice trades. Attack "windup is a tuning problem".
- Implementation details that separate a formula from a controller: parallel against standard form and why
  vendor gains do not transfer, $\Delta t$ inside or outside the gains, storing the integral in output units
  so that a gain change does not bump the output, bumpless manual-to-automatic transfer, output slew limits,
  fixed period and what jitter does, NaN or stale sensor input leading to a defined safe output.
- Tuning as a procedure: identify a first-order-plus-dead-time model, apply Skogestad's SIMC rule with the
  arithmetic shown (plan: $K_c = 0.05$ per °C, $T_i = 32$ s for $\tau_c$ equal to the dead time), then
  compare with Ziegler-Nichols from the measured ultimate gain. Report rise time, overshoot, settling time
  and response to a load disturbance, since a loop tuned only on setpoint steps is half tuned. Give a
  symptom table: slow creep, ringing, noisy actuator, offset, slow growing oscillation.
- **Build and run:** `examples/` holds the plant library, the controller stages, a gain-sweep program that
  prints the stability boundary next to the derived value, and a runner that writes CSV. Tests assert the
  derived steady states and the two discrete stability limits. Also build a small integer P-only loop for
  Cortex-M4 and run it with the QEMU kit in `firmware-labs/common/qemu-stm32f4/`, comparing its trace with
  the host trace value for value: this proves the arithmetic is portable, and it says nothing about timing.
- **Lab: an integer cruise controller.** Vehicle model given (mass, linear drag, engine lag, throttle
  0-100 %, a hill). The learner writes a PI module using only integers (speed in mm/s, output in 0.01 %,
  scaled integrator with a documented overflow bound) with anti-windup, bumpless manual/automatic transfer
  and defined behaviour on a missing speed sample. Tests check overshoot after a 20 to 30 m/s step,
  recovery after a hill steep enough to saturate the throttle, no output jump on transfer, and integrator
  range at extreme inputs. Feasible (plan: overshoot 4.3 m/s without anti-windup, under 0.1 m/s with; the
  9 % hill costs about 1 m/s in both cases because the engine is simply out of force, and the README should
  say why no controller can fix that). The skeleton returns a fixed throttle and must fail.
- Boundaries. Not here: PWM and timer setup (tb-4-06), ADC scaling and sensor filtering (tb-4-07, tb-7-03),
  motor models and cascaded loops (tb-7-02), tasks and priorities (tb-4-17). Laplace transforms, Bode plots,
  root locus and state feedback get one honest paragraph naming what they add and pointing to Franklin,
  Powell and Emami-Naeini and to Åström and Murray, *Feedback Systems*.
- Safety and honesty: a real heater needs protection that does not depend on this loop (thermal fuse or
  independent cut-out, sensor-fault detection, watchdog-driven output off). Say that gains found on the
  model are starting points only and that nothing was run on a physical heater or vehicle. The integer PID
  step in the programming challenges is a single function; this lab is a complete module, so do not print a
  finished integer PI in the chapter.

### tb-7-02-motors-actuators-and-drivers

- **Worked example for the whole chapter: choose and drive a 12 V brushed DC motor for one robot wheel.**
  Illustrative motor: $R = 2\ \Omega$, $L = 1$ mH, $K_t = K_e = 0.02$ (SI units), rotor inertia
  $10^{-5}$ kg·m², friction torque 3 mN·m. Go from the load (mass, wheel radius, acceleration, slope) to
  torque and speed, to a gear ratio, to current, to the driver's ratings, to PWM frequency, to a simulated
  start, stop and reversal. Every later section answers a question this example raises.
- Derive the machine from physics the reader has: force on a conductor gives $T = K_t i$, induced voltage
  gives $e = K_e \omega$, and power balance shows $K_t = K_e$ in SI units. Write both equations (electrical
  and mechanical), separate the time scales ($L/R = 0.5$ ms, $RJ/(K_tK_e) = 50$ ms) and show why the
  inductance can be ignored when simulating speed but not when choosing PWM frequency.
- The torque-speed line: stall current and torque, no-load speed, maximum mechanical power at half of
  no-load speed, efficiency, and why that power point is a poor place to run continuously. Extract $R$ and
  $K_t$ from the four numbers a datasheet usually gives. Gear ratio: torque up, speed down, reflected
  inertia divided by the ratio squared. Attack "a motor draws its rated current": current follows load, and
  start and stall draw 6 A here while free running draws about 0.15 A.
- **Same motor in ngspice.** Model it as R, L and a back-EMF source, with rotor speed as the voltage on a
  capacitor whose value is the inertia. Explain the analogy term by term. Run the 12 V start and compare
  ngspice, a small C integrator and the hand calculation in one table (plan from ngspice: peak current
  5.79 A, final speed 585 rad/s, 0.152 A running, 63 % of final speed near 47 ms).
- Switching a winding: derive the voltage spike from $v = L\,di/dt$ and $\tfrac12LI^2 = \tfrac12CV^2$, show it
  in ngspice without a diode (plan: thousands of volts on an ideal 100 pF node, which means a real transistor
  breaks down first), then with a diode. Derive ripple $\Delta I = V D(1-D)/(Lf)$ and verify it (plan: 0.156 A
  simulated against 0.15 A calculated at 20 kHz, 50 % duty). Use it to choose the frequency against switching
  loss and audible noise.
- The H-bridge: the four legal states and the forbidden one, slow and fast decay with the current path drawn
  for each, coast against brake, sign-magnitude against locked-antiphase drive. **Shoot-through** in ngspice
  with generic MOSFETs: zero dead time against a few hundred nanoseconds (plan: 87 A spike against 0.19 A).
  Explain that dead time belongs in hardware and that software cannot provide it reliably.
- What the microcontroller provides: complementary outputs, dead-time generator and break input on an
  advanced timer (`TIM_CCER_CC1NE`, `TIM_BDTR_DTG`, `TIM_BDTR_MOE`, `TIM_BDTR_BKE`, checked in the CMSIS
  header). Work the piecewise DTG encoding for one target dead time in a small host-tested calculator and
  name the RM0390 section to confirm it against. Stop at the calculator: no timer driver. QEMU does not make
  PWM pins observable, so nothing here claims a waveform from it.
- **Energy has to go somewhere.** Reversal at full speed applies supply plus back-EMF, so about twice stall
  current. Controlled braking returns energy to the bus: the rotor stores 1.7 J here, and if all of it reached
  a 470 µF capacitor at 12 V the bus would reach about 86 V (upper bound, losses ignored). Cover battery
  against diode-fed supply, brake resistor, bulk capacitance, and winding heating as $I^2R$ over time.
- Closing the loop on a motor: inner current loop, speed loop, position loop, and why each must be several
  times faster than the one outside it. Reuse the PI from 7.01 for speed only and show one simulated load step.
  Leave the full cascade as a design exercise.
- Other actuators, each by the one mechanism that decides its use, about half a page each: hobby servo
  (closed loop inside, 1-2 ms pulse at 50 Hz, stall current that resets a shared supply), stepper (open-loop
  position, torque falling with speed, lost steps without any error signal, why it needs an acceleration ramp,
  microstepping gives smoothness more than accuracy), brushless (same $K_t$ and $K_e$ physics, commutation
  moved into electronics, six-step from Hall sensors against field-oriented control in one paragraph), solenoid
  and relay (pull-in against hold current). End with a selection table.
- Choosing a driver part: how to read supply range, continuous against peak current, thermal resistance,
  current sensing, under-voltage lockout, fault output and input state during microcontroller reset. Teach the
  procedure on parameters named generically; mention a real part only if the author is certain of the fact, and
  otherwise mark it (unverified). Include the temperature-rise arithmetic for a bridge with a stated
  on-resistance.
- **Build and run:** ngspice netlists for start, missing diode, ripple and shoot-through, run in batch mode
  with `.meas` results checked by a script against the hand calculations and a stated tolerance; the C motor and
  bridge simulator; the dead-time calculator with tests at each range boundary.
- **Lab: a drive supervisor.** The simulator is given: bridge average model, motor, a supply that cannot absorb
  current, and a 1000 µF bus. The learner writes the 1 kHz function between "requested duty" and "applied duty":
  current limiting from estimated back-EMF, brake-resistor switching with hysteresis, an $I^2t$ thermal
  derating and a latched fault with explicit reset. Tests command a full reversal and a stall. Feasible (plan:
  pass-through reaches 11.2 A; with the limit at 3 A the reversal takes about 0.21 s instead of 0.13 s; without
  the brake resistor the bus climbs to about 31 V, with it 15.5 V). The skeleton passes the request through and
  must fail on current, voltage and thermal tests.
- Boundaries. Not here: MOSFET gate charge, on-resistance and device physics (tb-5-04), regulators (tb-5-06),
  timer registers and basic PWM (tb-4-06), PID theory (tb-7-01), encoders and speed estimation (tb-7-03), CAN
  servo drives (tb-4-13). Stepper ramp generation is an implementation exercise, not a second worked example.
- Safety and honesty: motors never run from a GPIO or from the USB 5 V rail of a development board; separate
  supply, common ground, fuse or current-limited supply, a way to remove power that does not go through
  firmware, wheels off the bench, eye protection for spinning parts, lithium battery handling. Low voltage only,
  never mains. State that ideal switches and generic MOSFET models do not predict heating, layout inductance,
  EMI or part survival, and that no motor was run.

### tb-7-03-sensors-and-state-estimation

- **Worked example for the whole chapter: the tilt angle of a platform from a gyroscope and an
  accelerometer.** The reader has used this kind of sensor in an Arduino posture project, so the hardware idea is
  familiar and the estimation is new. A seeded generator produces 60 s at 100 Hz with known true angle, a slowly
  wandering gyro bias near 1.5 °/s, noise on both sensors and a 10 s burst of shaking. Known truth is the point:
  every method is scored with the same RMS error.
- What a measurement is: true value plus offset, scale error, noise, quantisation, delay and occasional nonsense.
  Define mean, variance, standard deviation and covariance from samples of the generator. Attack three
  confusions: resolution is not accuracy, averaging reduces noise by $\sqrt n$ but never bias, and a filtered
  signal is a late signal (compute the lag of a moving average).
- How the two sensors fail, from physics: an accelerometer measures specific force, so it reads gravity only
  when nothing else accelerates; a gyro measures rate, so integration turns bias into growing error. Derive the
  tilt formula with `atan2`, including the range and singular direction. Show each alone (plan: accelerometer
  2.0° RMS when quiet and 4.8° over the full record, gyro integration about 89° wrong after 60 s).
- Calibration before fusion: stationary gyro bias, two-point and six-position accelerometer offset and scale,
  what temperature does to both. Timestamps: sample at the sensor, not where the value is consumed; show the
  error from a constant 20 ms offset at a known rate.
- Complementary filter: derive it as a low-pass on one path and the matching high-pass on the other, relate
  $\alpha$ to a time constant, then **derive the remaining error $b\tau$ from gyro bias** and confirm it. The
  sweep has a minimum: small time constants pass noise and shaking, large ones pass bias (plan: RMS 2.4°, 0.91°,
  2.9° and 13.7° for $\alpha$ = 0.9, 0.98, 0.995 and 0.999). This is the argument for estimating the bias.
- **Core derivation: combine two uncertain numbers.** Minimise the variance of a weighted average and obtain
  inverse-variance weighting; rewrite it as "prediction plus gain times surprise". Add a predict step in which
  variance grows. That is the scalar Kalman filter, and the reader should be able to reproduce it on paper. Do
  one numeric predict-update cycle by hand in the text, then check it in code.
- Extend to two states, angle and gyro bias. Write every matrix product out by component before showing matrix
  notation. Explain how a bias that is never measured becomes observable through its effect on the angle, and
  when it does not. Result on the same data (plan: about 0.20° RMS, bias recovered as 1.46 °/s).
- What the filter is and is not: after convergence the gains are constants (plan: 0.0047 and -0.0010), so it
  behaves as a fixed-gain filter that also estimates bias. Most of the improvement over the complementary filter
  comes from the bias state, not from a special algorithm; prove it by adding an integral term to the
  complementary filter as an exercise. Attack "a Kalman filter removes noise" and "P is the actual error".
- **Consistency and tuning.** Q and R are claims about the world. Teach the innovation test: the normalised
  innovation squared should average about 1 for a scalar measurement (plan: 1.00 in quiet motion, 29 during the
  shaking). Use it to detect a wrong R, to gate outliers and to explain divergence: too small a Q makes the filter
  confident and deaf. Include a wrong-sign or degrees-against-radians bug and show how the innovations expose it.
- Quadrature encoders: the four-state table, direction, illegal transitions, counts per revolution against lines,
  counter wrap handled by unsigned subtraction. Speed estimation by counting against timing: derive the resolution
  of each and the crossover speed (1024 counts per revolution over 10 ms resolves only 0.61 rad/s). Name the
  hardware route (timer encoder mode, `TIM_SMCR_SMS`) without writing a driver.
- Numerical implementation: single precision on a Cortex-M4F, keeping P symmetric and positive, limiting $\Delta t$
  after a gap, initialisation, angle wrap in the innovation, and predict-only operation during dropouts. One
  paragraph each on the extended Kalman filter, 3-D orientation with quaternions, and SLAM: what problem each
  solves and why it is not in this chapter.
- **Build and run:** the generator, a scoring harness, the accelerometer, gyro, complementary and two-state
  filters, the quadrature decoder and the two speed estimators. Tests check the hand-computed cycle, the predicted
  bias error, the RMS ordering and the innovation average within stated limits on fixed seeds. Use a small in-tree
  generator, since library random functions differ between platforms.
- **Lab: how far is the wall.** A robot drives toward a wall and stops. Wheel odometry has a 5 % scale error and
  noise; a range sensor reports at 10 Hz with 2 cm noise, false echoes and a two-second dropout. The learner
  writes a scalar filter with predict, update, innovation gate and dropout handling. Tests check RMS error,
  worst-case error, that variance grows during the dropout, that false echoes are rejected, and that the filter
  recovers if its starting guess is wrong, which forces a rule for "too many rejections in a row". Feasible (plan:
  about 1 cm RMS gated against 11-16 cm ungated on three seeds). The skeleton returns raw range and must fail.
- Boundaries. Not here: ADC sampling and anti-aliasing (tb-4-07), I2C and SPI transfers (tb-4-11, tb-4-12), register
  maps of specific parts (hw-lab-08), Q15 filter arithmetic (fw-lab-12), use of the estimate in a controller
  (tb-7-01, tb-7-04). No magnetometer heading, GPS or camera beyond a row in the sensor comparison table.
- Honesty: synthetic noise is white and Gaussian because the generator makes it so; real inertial noise has bias
  instability, vibration rectification and temperature drift. Say that the RMS figures describe the generator, not
  a sensor, and give the measurement procedure the reader would run on hardware (log a stationary sensor, estimate
  variance, compare). No datasheet noise figure is quoted unless checked, otherwise it is marked (unverified).

### tb-7-04-robot-software-architecture-and-ros2

- **ROS 2 is not installed on the build machine.** The chapter therefore teaches the mechanisms with a small C++20
  message graph that is built and run here, then maps each one to its ROS 2 name. ROS 2 code appears only as short
  reference excerpts headed "not built in this repository". No `ros2`, `colcon` or RViz output is printed, invented
  or paraphrased as if observed.
- **Worked example for the whole chapter: the robot that hits the wall with correct code.** A differential-drive robot
  approaches a wall at 0.5 m/s. A range topic publishes at 20 Hz, an obstacle node takes 60 ms per message and must stop
  the robot at 0.30 m, and a planner callback takes 400 ms once per second. Every node passes its own unit tests. With a
  queue of 10 the robot stops at 0.04 m, with a queue of 1 at about 0.25 m, and giving the obstacle node its own thread
  while keeping the queue of 10 does not help at all, 0.04 m (plan). The chapter exists to make the reader able to
  predict those three numbers.
- Why robot software is split up: sense, estimate, plan, act at different rates and with different consequences of
  failure. Draw the graph for the example with rate, deadline and owner on every edge. Include the costs: a function call
  becomes a message, so ordering, latency and partial failure become design questions. State when a single loop is better.
- Build the mechanism in stages, each run and traced: typed messages with a timestamp and a frame name, topics, publisher
  and subscriber queues, timers, then an executor that picks one ready callback at a time and runs it to completion.
  Everything runs in **virtual time**, with a declared cost per callback, so traces are identical on every machine.
- **Queues and staleness, the core analysis.** With "keep the newest N", a subscriber slower than its publisher always
  has a full queue, and the message it handles is up to $N \cdot T_{pub}$ old (10 at 50 ms gives 0.5 s, or 0.25 m of travel).
  Derive stopping distance as threshold minus speed times total age, compare with the trace, then choose N from the
  meaning of the data: 1 for state, more for events that must all be seen. Attack "a bigger queue is safer".
- Executor behaviour: a long callback delays every other callback in the same thread. Measure response time of the
  control timer with and without the planner, compute the bound, then fix it by splitting the work, moving it to another
  thread or giving it a worker with a result message. Show the new hazard that comes with threads (shared state between
  callbacks) and connect it to callback groups.
- Quality of service as a contract: reliability, durability, history, depth, deadline. Implement depth and latched last
  value in the example graph, then give the request-against-offer rule and a compatibility table, with the classic failure
  of a reliable subscriber that never hears a best-effort publisher. Explain why reliable delivery of old sensor data can
  be worse than loss.
- Services and actions: request and reply against long-running goals with feedback and cancellation; why a blocking
  service call inside a callback deadlocks a single-threaded executor, reproduced in the example graph with a detected
  "no progress" state instead of a hang. Parameters, launch and lifecycle states (unconfigured, inactive, active,
  finalized) as start-up ordering made explicit.
- Frames and motion: derive differential-drive kinematics from two wheel speeds, integrate pose exactly along an arc, then
  2-D transforms as compose and invert, with one worked chain map to odom to base to sensor. Explain why odom is continuous
  but drifts while map is correct but may jump (REP 105), units and axes (REP 103), and why a transform must be looked up at
  the measurement time. Show the position error from using the latest transform while turning.
- Safety structure: the motion command expires, so silence means stop; arbitration between teleoperation, autonomy and
  emergency stop; limits enforced closest to the actuator; hardware stop independent of all of it. Where hard real time
  belongs: current and speed loops on the microcontroller (7.02), estimation and planning on Linux, and what micro-ROS adds
  to that boundary in one paragraph.
- Recording and replay: log every message with its timestamp, replay into one node, and get the same output twice. Use the
  replay to turn the wall collision into a regression test. This is the idea behind rosbag2, and virtual time is the idea
  behind simulated clock.
- ROS 2 reference section, last and compact: package, node, topic, `rclcpp` executor, QoS profile, tf2, launch, bag,
  lifecycle and `ros2_control`, each tied to the part of the example that taught it. Files under `examples/ros2-reference/`
  are small (one publisher and subscriber pair, one launch file, one `package.xml`). Say exactly what was checked: Python
  syntax with `py_compile` and well-formed XML, nothing more. Give a "when you install it" checklist of commands with the
  observation to look for and no output. Name no distribution as "current"; tell the reader how to check support dates. Mark
  version-dependent executor details (unverified) unless read in the source.
- **Build and run:** the graph library (a few hundred lines, no sockets, no serialisation, no threads in the default build),
  the wall scenario in its three configurations with a printed message timeline, the blocking-service demonstration, the
  kinematics and transform code, and record and replay. Tests assert stop distances, message ages, transform round trips and
  identical replay, with gcc and clang and with address and undefined-behaviour sanitizers.
- **Lab: the command arbiter.** The learner writes the node that stands between every source of motion commands and the
  wheels: priority between emergency stop, teleoperation and autonomy; per-source expiry; a stop latch that needs an
  explicit reset; speed and acceleration limits; handling of messages that arrive late, out of order or stamped in the
  future. Tests replay timed scripts in virtual time and check both the output and the maximum time from last valid command
  to zero speed. The skeleton forwards the most recent message and must fail on expiry, priority and latch tests.
- Boundaries and honesty. Not here: threads, mutexes and condition variables (tb-2-07), Linux scheduling (tb-6-03), RTOS
  priorities (tb-4-17), MQTT (tb-6-13), consensus and clocks across machines (tb-6-17), planning and SLAM algorithms. The
  example graph is a teaching model: it does not reproduce DDS discovery, serialisation, network loss or the scheduling
  details of `rclcpp`, and stop distances ignore braking dynamics. Keep it away from any monitoring agent, serial frame format
  or heartbeat product so that it cannot serve as a SENTINEL component.

## Sources the authors may rely on

Confirm section titles before citing a section. Do not cite page numbers.

| Chapter | Sources, by title |
|---|---|
| 7.01 | Franklin, Powell and Emami-Naeini, *Feedback Control of Dynamic Systems*; Åström and Murray, *Feedback Systems: An Introduction for Scientists and Engineers*; Skogestad, "Simple analytic rules for model reduction and PID controller tuning", *Journal of Process Control*, 2003; Ziegler and Nichols, "Optimum Settings for Automatic Controllers", *Transactions of the ASME*, 1942 |
| 7.02 | Horowitz and Hill, *The Art of Electronics* 3e; ST RM0390 (advanced-control timers); the ngspice user's manual |
| 7.03 | Thrun, Burgard and Fox, *Probabilistic Robotics*; Kalman, "A New Approach to Linear Filtering and Prediction Problems", 1960; Welch and Bishop, "An Introduction to the Kalman Filter" |
| 7.04 | The ROS 2 documentation (by page title); REP 103 and REP 105; Macenski et al., "Robot Operating System 2: Design, architecture, and uses in the wild", *Science Robotics*, 2022; Casini et al., "Response-Time Analysis of ROS 2 Processing Chains Under Reservation-Based Scheduling", ECRTS 2019; `github.com/ros2/rclcpp` |

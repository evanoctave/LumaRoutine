---
id: ip-mock-11-design-conveyor-controller
title: "Embedded system design B: conveyor motor controller with safety stop"
type: guide
domain: career
tags: [interview, mock-interview, system-design]
difficulty: 4
status: draft
prerequisites: []
next: []
verified: "rendered from the YAML pack by mock_interview.py; content not reviewed by an interviewer"
updated: 2026-12-23
---

# Embedded system design B: conveyor motor controller with safety stop

> Interviewer copy: contains what strong answers show. Candidates practising alone should use `mock_interview.py run` instead of reading this page.

A real-time control design where safety and timing matter more than connectivity.

Format: system design. Length: 50 minutes. Source of truth: [mock-11-design-conveyor-controller.yaml](mock-11-design-conveyor-controller.yaml) (edit that, then run `render`).

Prepare with chapters: `tb-7-01-feedback-control-and-pid`, `tb-7-02-motors-actuators-and-drivers`, `tb-4-06-timers-and-pwm`, `tb-4-09-watchdogs-and-fault-handling`.

## Candidate brief

Design the controller for one DC-motor conveyor: hold a set speed under changing load, stop
safely on an emergency button or a jam, and report status to a supervising computer.

## Interviewer setup

Hold until asked: speed within 5 percent; stop motion within 500 ms; encoder available;
serial or CAN link to the supervisor; people work next to the belt. This is an interview
exercise, not a safety design: real machinery falls under standards and qualified review.

## Script

### Requirements and hazards (minute 0 to 8)

Say: "What do you need to know, and what can hurt someone?"

**q1** (`system-design`)

List requirements and hazards before drawing.

Strong answer shows:

- Speed, load, stop time, what safe state means, restart rules
- Says that software alone must not be the emergency stop

Probes:

- Is power-off always the safe state?

### Hardware and control (minute 8 to 28)

Say: "Draw it."

**q2** (`hardware-design`)

Draw the power and signal path from supply to motor, including the emergency stop.

Strong answer shows:

- Driver or H-bridge, current sensing, encoder into a timer, flyback handling
- E-stop removes drive power in hardware and also signals the MCU; driver disabled by default during reset

Probes:

- What do the PWM pins do while the MCU is in reset?

**q3** (`firmware-design`)

Design the speed loop: rate, inputs, output, and what happens when the output saturates.

Strong answer shows:

- Fixed-rate timer-driven loop, speed from encoder counts, PI or PID output to duty
- Limits integrator windup; checks encoder resolution against loop rate

Probes:

- How do you tune it without breaking anything?

### Faults and software structure (minute 28 to 45)

Say: "Now break it."

**q4** (`firmware-design`)

How do you detect a jam, a disconnected encoder and a hung main loop, and what does each do?

Strong answer shows:

- Current high with speed low; drive applied with no counts; watchdog
- Latched fault state, explicit operator reset, no automatic restart
- Note that an open encoder makes a naive PID drive flat out

Probes:

- Show the state machine with its transitions.

**q5** (`firmware-design`)

What runs in interrupts, what runs elsewhere, and how does the supervisor link avoid disturbing control?

Strong answer shows:

- Control and protection at highest priority with bounded time; communication buffered and lower
- Command timeout leads to a defined behaviour

Probes:

- How would you measure loop jitter?

### Wrap-up (minute 45 to 50)

Say: "How would you test this before it moves a real belt?"

**q6** (`system-design`)

Give your test plan in order.

Strong answer shows:

- Host tests of state machine and control, hardware-in-the-loop or bench motor with current limit, fault injection

## Scoring sheet

Score 1 to 5. Result = sum of (weight x score / 5).

| Criterion | Weight | 5 looks like | 1 looks like | Score |
|---|---|---|---|---|
| Requirements and hazards | 20 | Safe state defined early | Safety never raised | |
| Hardware design | 20 | Stop path independent of software | GPIO straight to motor | |
| Control and timing | 25 | Fixed rate, saturation handled | Delay-loop timing | |
| Fault handling | 25 | Detect, latch, require reset | Retry blindly | |
| Test plan and communication | 10 | Staged and measurable | Plug it in and see | |

## Debrief template

- Date, mode (friend or recorded), interviewer:
- Weighted result:
- Best moment:
- Weakest answer, and the correct answer in your own words:
- Which hazard did the interviewer have to raise?
- Which fault had no detection method?
- Chapter or lab to revisit, with a date:

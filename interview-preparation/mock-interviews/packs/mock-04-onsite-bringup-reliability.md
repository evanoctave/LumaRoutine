---
id: ip-mock-04-onsite-bringup-reliability
title: "Embedded on-site technical C: startup, faults, reliability, bring-up"
type: guide
domain: career
tags: [interview, mock-interview, technical-on-site]
difficulty: 4
status: draft
prerequisites: []
next: []
verified: "rendered from the YAML pack by mock_interview.py; content not reviewed by an interviewer"
updated: 2026-12-23
---

# Embedded on-site technical C: startup, faults, reliability, bring-up

> Interviewer copy: contains what strong answers show. Candidates practising alone should use `mock_interview.py run` instead of reading this page.

What happens before main, what happens after a crash, and how you approach a dead board.

Format: technical on-site. Length: 60 minutes. Source of truth: [mock-04-onsite-bringup-reliability.yaml](mock-04-onsite-bringup-reliability.yaml) (edit that, then run `render`).

Prepare with chapters: `tb-4-02-bare-metal-programming-and-startup`, `tb-4-09-watchdogs-and-fault-handling`, `tb-4-25-low-power-design`, `tb-5-15-hardware-troubleshooting-and-bring-up`.

## Candidate brief

One hour of scenarios. Say what you would measure, not only what you believe.

## Interviewer setup

In the scenarios, answer the candidate's measurements with plausible results and let them
narrow down. Keep your chosen root cause consistent.

## Script

### Startup and memory (minute 0 to 15)

Say: "Begin at power-on."

**q1** (`embedded`, bank id `iq-tb-4-02-bare-metal-programming-and-startup-01`)

Walk me through everything between power-on and the first line of main.

Strong answer shows:

- Loads the initial stack pointer and reset handler from the vector table
- Startup copies .data from flash to RAM and zeroes .bss, sets up the FPU or clocks as needed, calls main

Probes:

- Which file tells the linker where .data lives at rest and where it runs?

**q2** (`debugging`, bank id `iq-tb-4-02-bare-metal-programming-and-startup-06`)

Firmware runs when started from the debugger but does nothing after a power cycle. What do you check?

Strong answer shows:

- Boot configuration, vector table location, image really in flash
- Something the debugger or its script was silently setting up; missing .data copy; waiting on a semihosting call

Probes:

- How would you get evidence without attaching in a way that changes the behaviour?

### Faults and watchdogs (minute 15 to 30)

Say: "Now it crashes."

**q3** (`debugging`)

The device lands in HardFault. How do you find the offending instruction?

Strong answer shows:

- Read the stacked PC from the exception frame on the stack selected by EXC_RETURN
- Inspect CFSR and HFSR, plus the fault address registers when marked valid
- Map the address with addr2line or the map file

Probes:

- The stack itself is corrupt. Now what?

**q4** (`firmware-design`)

Where do you refresh the watchdog in a system with three periodic jobs, and why not in a timer interrupt?

Strong answer shows:

- Refresh from one place only after every job has checked in within its deadline
- A timer ISR keeps firing while the main code is stuck, so it proves nothing
- Records the reset cause on the next boot

Probes:

- How do you avoid an endless reset loop?

### Bring-up scenario (minute 30 to 45)

Say: "A new board arrives. You apply power and nothing happens: no LED, debugger cannot connect."

**q5** (`hardware-design`)

Talk me through your first fifteen minutes.

Strong answer shows:

- Visual inspection, then current draw, then each rail with a meter, before touching firmware
- Checks reset line, boot pins, clock, debug wiring and ground
- Changes one thing at a time and writes it down

Probes:

- The 3.3 V rail reads 1.9 V and the regulator is hot. Next step?

### Low power (minute 45 to 55)

Say: "Last topic: battery life."

**q6** (`firmware-design`)

A node draws 20 mA for 100 ms each minute and 10 microamps otherwise. Estimate life on a 1000 mAh cell and say what you would check.

Strong answer shows:

- Average about 0.043 mA, so roughly 23000 hours, about 2.6 years on paper
- Then derates: regulator quiescent current, self-discharge, temperature, peak current, floating inputs

Probes:

- Measured sleep current is 2 mA. How do you hunt it down?

### Wrap-up (minute 55 to 60)

Say: "Questions for me?"

**q7** (`behavioral`)

Tell me how you decide you have enough evidence to call something the root cause.

Strong answer shows:

- Can turn the fault on and off at will and explains every symptom

## Scoring sheet

Score 1 to 5. Result = sum of (weight x score / 5).

| Criterion | Weight | 5 looks like | 1 looks like | Score |
|---|---|---|---|---|
| Systematic debugging | 35 | Hypothesis, measurement, conclusion, in order | Random changes | |
| Startup and fault knowledge | 25 | Accurate mechanism | Vague | |
| Reliability design | 25 | Detects, records and recovers | Reset and hope | |
| Estimation and communication | 15 | Shows units and sanity-checks | No numbers | |

## Debrief template

- Date, mode (friend or recorded), interviewer:
- Weighted result:
- Best moment:
- Weakest answer, and the correct answer in your own words:
- Did you measure before theorising? Where did you not?
- Which fault register or startup step did you have to guess?
- Chapter or lab to revisit, with a date:

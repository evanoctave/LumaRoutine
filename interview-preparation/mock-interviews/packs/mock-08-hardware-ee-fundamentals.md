---
id: ip-mock-08-hardware-ee-fundamentals
title: "Hardware and electrical fundamentals"
type: guide
domain: career
tags: [interview, mock-interview, technical-on-site]
difficulty: 3
status: draft
prerequisites: []
next: []
verified: "rendered from the YAML pack by mock_interview.py; content not reviewed by an interviewer"
updated: 2026-12-23
---

# Hardware and electrical fundamentals

> Interviewer copy: contains what strong answers show. Candidates practising alone should use `mock_interview.py run` instead of reading this page.

The circuit questions a firmware candidate is commonly expected to handle.

Format: technical on-site. Length: 45 minutes. Source of truth: [mock-08-hardware-ee-fundamentals.yaml](mock-08-hardware-ee-fundamentals.yaml) (edit that, then run `render`).

Prepare with chapters: `tb-5-01-circuit-analysis-dc`, `tb-5-02-transient-and-ac-analysis`, `tb-5-04-mosfets`, `tb-5-08-analog-digital-interfacing`, `tb-5-14-test-equipment-oscilloscopes-logic-analyzers`.

## Candidate brief

45 minutes with pencil and paper. A calculator is allowed. State units.

## Interviewer setup

Ask for a drawing first, numbers second, sanity check third.

## Script

### DC and passives (minute 0 to 15)

Say: "Basics with numbers."

**q1** (`electronics`)

Make 3.3 V from a 5 V logic signal with two resistors. Pick values, and say when this is a bad idea.

Strong answer shows:

- For example 1.8 kilohm over 3.3 kilohm gives about 3.24 V
- Source and load impedance matter; unsuitable for powering anything or for fast edges with high values

Probes:

- What does a 1 kilohm load do to the output?

**q2** (`electronics`)

Choose a series resistor for an LED with 2.0 V forward drop on a 3.3 V pin at about 5 mA.

Strong answer shows:

- (3.3 - 2.0) / 0.005 = 260 ohm, use 270 ohm
- Checks the pin current limit in the datasheet

Probes:

- Why not drive it with no resistor?

**q3** (`electronics`)

10 kilohm and 100 nF form a low-pass filter. Give the time constant and cutoff frequency.

Strong answer shows:

- 1 ms, about 159 Hz
- Output reaches about 63 percent after one time constant

Probes:

- What does this do to a button signal, and why might the input need a Schmitt trigger?

### Switching and interfacing (minute 15 to 30)

Say: "Now drive something real."

**q4** (`hardware-design`, bank id `iq-tb-4-04-gpio-06`)

Switch a 12 V relay from a 3.3 V microcontroller. Draw it.

Strong answer shows:

- Low-side logic-level N-channel MOSFET or NPN with base resistor
- Flyback diode across the coil, gate pull-down, common ground

Probes:

- What happens without the diode?
- Which datasheet figure tells you the MOSFET is on at 3.3 V?

**q5** (`electronics`)

A 12-bit ADC with a 3.3 V reference reads 2048. What voltage, and what is one step? What is aliasing?

Strong answer shows:

- About 1.65 V, step about 0.81 mV
- Content above half the sample rate folds down; needs an analog filter before sampling

Probes:

- A 900 Hz tone sampled at 1 kHz appears at what frequency?

**q6** (`electronics`)

How do you choose I2C pull-ups? What goes wrong at each extreme?

Strong answer shows:

- Too large: slow rising edges with bus capacitance
- Too small: the device cannot pull below its low-level threshold within its sink current

Probes:

- Estimate the maximum for 100 pF and a 300 ns rise time limit.

### Measurement (minute 30 to 40)

Say: "You have a meter, a scope and a logic analyzer."

**q7** (`hardware-design`)

Which instrument for: a wrong rail voltage, a corrupted SPI transfer, ringing on a clock edge?

Strong answer shows:

- Meter for DC, logic analyzer for protocol decode, scope for analog shape
- Short probe ground for fast edges; 10x probe loads less

Probes:

- Why can the logic analyzer show a clean signal that is not clean?

### Wrap-up (minute 40 to 45)

Say: "Questions for me?"

**q8** (`behavioral`)

What have you measured yourself, and with what?

Strong answer shows:

- An honest answer, including 'only with a meter so far' followed by what is being learned

## Scoring sheet

Score 1 to 5. Result = sum of (weight x score / 5).

| Criterion | Weight | 5 looks like | 1 looks like | Score |
|---|---|---|---|---|
| Circuit analysis | 35 | Correct values with units and a check | Cannot apply Ohm's law to a new circuit | |
| Interfacing and protection | 30 | Thinks about current, voltage and transients | Connects anything to a pin | |
| Measurement | 20 | Right tool with its limitation | Tool names only | |
| Honesty and communication | 15 | Says what is unknown | Bluffs | |

## Debrief template

- Date, mode (friend or recorded), interviewer:
- Weighted result:
- Best moment:
- Weakest answer, and the correct answer in your own words:
- Which calculation was slowest? Do five variants of it.
- Which of these have you never done on a bench? Put it on the lab list.
- Chapter or lab to revisit, with a date:

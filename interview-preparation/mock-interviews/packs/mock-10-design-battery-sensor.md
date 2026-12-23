---
id: ip-mock-10-design-battery-sensor
title: "Embedded system design A: battery-powered wireless temperature sensor"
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

# Embedded system design A: battery-powered wireless temperature sensor

> Interviewer copy: contains what strong answers show. Candidates practising alone should use `mock_interview.py run` instead of reading this page.

Requirements, power budget, architecture, failure handling and updates for a small product.

Format: system design. Length: 50 minutes. Source of truth: [mock-10-design-battery-sensor.yaml](mock-10-design-battery-sensor.yaml) (edit that, then run `render`).

Prepare with chapters: `tb-4-25-low-power-design`, `tb-4-27-wireless-and-embedded-networking`, `tb-4-16-ota-firmware-updates`, `tb-4-22-firmware-architecture-patterns`.

## Candidate brief

Design a sensor that reports room temperature to a server and runs from a battery for as long
as is practical. 50 minutes, one whiteboard. Ask what you need to know.

## Interviewer setup

Hold these until asked: report every 5 minutes; accuracy 0.5 degree C; indoor; 200 units;
target life 2 years; a gateway exists; users swap batteries. If never asked, note it.

## Script

### Requirements (minute 0 to 8)

Say: "Here is the one-line brief. Over to you."

**q1** (`system-design`)

What do you need to know before you design anything?

Strong answer shows:

- Report rate, accuracy, lifetime, range and gateway, environment, unit cost and count, update and provisioning needs
- Restates requirements and picks the ones that drive the design

Probes:

- Which requirement is most expensive?

### Architecture and power (minute 8 to 28)

Say: "Draw the blocks, then tell me whether the battery lasts."

**q2** (`system-design`)

Block diagram: parts by category, buses, power tree. Which radio and why?

Strong answer shows:

- MCU with a deep sleep mode, digital sensor on I2C, low-power radio matched to range and gateway
- Compares Wi-Fi association cost with BLE or a sub-GHz link using reasons, not brand names

Probes:

- What must be powered off in sleep?

**q3** (`system-design`)

Estimate average current and battery capacity needed for two years.

Strong answer shows:

- States assumed currents and durations as assumptions
- Duty-cycle average plus sleep floor, then margin for self-discharge, regulator and temperature

Probes:

- Halve the report rate: how much do you gain?

### Firmware and failure (minute 28 to 45)

Say: "Now the unhappy paths."

**q4** (`firmware-design`)

Draw the firmware state machine. What happens when the gateway is away for a day?

Strong answer shows:

- Sleep, measure, transmit, back off; bounded retries
- Buffers readings with a stated policy when full; watchdog; reset cause recorded

Probes:

- All 200 units regain the gateway at once. Problem?

**q5** (`firmware-design`)

How do you update firmware in the field without bricking units?

Strong answer shows:

- Image verified before use, two slots or a recovery path, rollback when the new image fails to confirm
- Authenticity check, not only a CRC

Probes:

- Power fails halfway. Walk through the next boot.

### Wrap-up (minute 45 to 50)

Say: "Summarise your riskiest assumption."

**q6** (`system-design`)

What would you prototype first, and how would you know it failed?

Strong answer shows:

- Measures sleep current and radio energy early with a pass threshold

## Scoring sheet

Score 1 to 5. Result = sum of (weight x score / 5).

| Criterion | Weight | 5 looks like | 1 looks like | Score |
|---|---|---|---|---|
| Requirements | 20 | Asks before designing | Starts with a favourite chip | |
| Architecture and trade-offs | 25 | Alternatives compared with reasons | One unexplained choice | |
| Power estimate | 20 | Arithmetic with assumptions and margin | No numbers | |
| Failure and update design | 25 | Offline, power loss and rollback handled | Happy path only | |
| Communication | 10 | Readable diagram, clear summary | Unfollowable | |

## Debrief template

- Date, mode (friend or recorded), interviewer:
- Weighted result:
- Best moment:
- Weakest answer, and the correct answer in your own words:
- Which requirement did you never ask about?
- Which number did you assume without saying so?
- Chapter or lab to revisit, with a date:

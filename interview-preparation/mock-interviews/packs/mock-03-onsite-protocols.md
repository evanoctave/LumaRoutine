---
id: ip-mock-03-onsite-protocols
title: "Embedded on-site technical B: buses, framing, driver design"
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

# Embedded on-site technical B: buses, framing, driver design

> Interviewer copy: contains what strong answers show. Candidates practising alone should use `mock_interview.py run` instead of reading this page.

Communication peripherals: timing, electrical behaviour, failure recovery and a testable driver.

Format: technical on-site. Length: 60 minutes. Source of truth: [mock-03-onsite-protocols.yaml](mock-03-onsite-protocols.yaml) (edit that, then run `render`).

Prepare with chapters: `tb-4-10-uart`, `tb-4-11-spi`, `tb-4-12-i2c`, `tb-4-13-can-bus`, `tb-4-21-hal-and-driver-design`.

## Candidate brief

One hour. You will draw waveforms, so have paper ready.

## Interviewer setup

Ask the candidate to draw. A correct drawing with labelled levels scores higher than a list.

## Script

### UART (minute 0 to 12)

Say: "Start with the simplest link."

**q1** (`embedded`)

Draw one 8N1 frame carrying 0x55. At 115200 baud, how long is it and what is the best byte throughput?

Strong answer shows:

- Idle high, low start bit, data least significant bit first (1,0,1,0,1,0,1,0), high stop bit
- 10 bit times, about 87 microseconds, 11520 bytes per second

Probes:

- How does the receiver find the middle of each bit?
- What does a 5 percent baud mismatch do?

**q2** (`debugging`, bank id `iq-tb-4-01-microcontroller-architecture-05`)

A UART printed correctly at the default clock and prints garbage after you enable the PLL. Why?

Strong answer shows:

- Baud divider was computed from the old peripheral clock
- Recompute from the actual bus clock; confirm by measuring one bit on the wire

Probes:

- No scope available. How else can you confirm?

### I2C and SPI (minute 12 to 30)

Say: "Now buses with a clock."

**q3** (`embedded`)

Draw an I2C register read from a sensor, from START to STOP, and say who drives SDA in each part.

Strong answer shows:

- START, address plus write, ACK, register number, ACK, repeated START, address plus read, ACK, data, NACK on the last byte, STOP
- Target drives ACK after address and writes, controller drives ACK or NACK after reads

Probes:

- Why open-drain?
- How do you choose the pull-up value?

**q4** (`debugging`)

After a reset in the middle of a transfer, SDA stays low and every I2C transaction fails. Explain and recover.

Strong answer shows:

- The target is still shifting out a 0 bit and waiting for clocks
- Toggle SCL as a GPIO, up to nine pulses, until SDA releases, then send STOP and reinitialise

Probes:

- Where in your driver does this live, and what bounds the wait?

**q5** (`embedded`)

What do CPOL and CPHA mean, and how do you find the right SPI mode for a new device?

Strong answer shows:

- CPOL is the idle clock level; CPHA selects sampling on the first or second edge
- Read the timing diagram in the datasheet, then confirm with a capture or a known ID register

Probes:

- The ID register reads 0xFF. List causes.

### CAN (minute 30 to 40)

Say: "A few questions about CAN."

**q6** (`embedded`)

How do two CAN nodes that start transmitting together resolve it without losing data?

Strong answer shows:

- Bitwise arbitration: dominant overrides recessive, a node that sends recessive and reads dominant backs off
- Lower identifier wins and continues undisturbed; the loser retries

Probes:

- Why termination at both ends?
- What is bus-off and what should firmware do about it?

### Driver design and code (minute 40 to 55)

Say: "Design the interface, then write the body of one function."

**q7** (`firmware-design`, bank id `iq-tb-4-03-memory-mapped-io-and-registers-07`)

Design a driver for an I2C temperature sensor so that most of it can be unit-tested on your laptop. Show the header.

Strong answer shows:

- Bus operations injected as function pointers or a small interface
- Every call can fail and returns an error code; timeouts are explicit
- Raw-to-degrees conversion is a pure function with its own tests, no floating point required

Probes:

- Write the conversion for a signed 16-bit big-endian value with 1/256 degree per count, returning millidegrees.

### Wrap-up (minute 55 to 60)

Say: "Questions for me?"

**q8** (`behavioral`)

What questions do you have about the hardware we work with?

Strong answer shows:

- Asks how boards are brought up and what tools engineers have at their desks

## Scoring sheet

Score 1 to 5. Result = sum of (weight x score / 5).

| Criterion | Weight | 5 looks like | 1 looks like | Score |
|---|---|---|---|---|
| Protocol knowledge | 30 | Draws correct waveforms and names drivers of each line | Confuses the buses | |
| Failure handling | 25 | Timeouts, recovery and error returns without being asked | Assumes success | |
| Design and testability | 30 | Clean interface, testable core | Globals and register access everywhere | |
| Communication | 15 | Thinks aloud, checks assumptions | Jumps to code | |

## Debrief template

- Date, mode (friend or recorded), interviewer:
- Weighted result:
- Best moment:
- Weakest answer, and the correct answer in your own words:
- Which waveform could you not draw from memory?
- Which failure did your driver ignore?
- Chapter or lab to revisit, with a date:

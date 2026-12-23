---
id: assess-fwd-01-rubric
title: "Firmware design 1 rubric"
type: assessment
domain: embedded
tags: [assessment, rubric]
difficulty: 3
status: draft
prerequisites: []
next: []
verified: "not calibrated against test takers"
updated: 2026-12-23
---

# Firmware design 1 rubric (100 points)

Score each line: full only if it is written down, not merely intended. Half if present but
incomplete or ambiguous. Zero if absent. Quote the sentence of yours that earns the points.

## Interface (25)

| Points | Criterion |
|---|---|
| 5 | Caller owns instance storage or an equivalent static scheme; two instances and a shared bus work (bus busy is handled) |
| 5 | Platform access is behind injectable operations, so a host fake needs no `#ifdef` in the driver |
| 5 | Every function states calling context (main or ISR) and is non-blocking |
| 5 | Errors are distinct codes a caller can act on; misuse (NULL, wrong state, second start) is defined |
| 5 | Sample delivery defines ownership, ordering, timestamp and how loss is signalled with the data |

## Timing and buffering (15)

| Points | Criterion |
|---|---|
| 5 | 4000 samples/s and 8 ms to overflow derived; watermark leaves stated margin |
| 5 | Burst duration and bus load computed with units |
| 5 | Software buffer sized from a stated worst-case application latency; timestamp method meets 2 ms |

## State machine (25)

| Points | Criterion |
|---|---|
| 8 | Reset, identify, configure, run, stop states with the 2 ms wait done without blocking |
| 7 | Level-type `DRDY` with an edge interrupt is handled: after draining, the level or count is re-checked |
| 5 | Every state that waits has a timeout; recovery has a bounded retry count and a terminal state |
| 5 | Shared data between ISR and main context is identified and protected |

## Errors (15)

| Points | Criterion |
|---|---|
| 5 | Overrun, CRC failure and sequence gap detected and counted separately; limit of 2-bit sequence numbers noted |
| 5 | Silent device and spontaneous reset both detected while running (not only at init) |
| 5 | Transfer errors, a stuck `DRDY` and `FAULT` have defined responses |

## Tests (15)

| Points | Criterion |
|---|---|
| 8 | At least 12 cases with observable expected results, including corrupted data, overrun, timeout, reset mid-run, counter wrap |
| 4 | The fake controls time and interrupt delivery order |
| 3 | Hardware checks name the instrument and the pass criterion |

## Decisions (5)

| Points | Criterion |
|---|---|
| 5 | Two real alternatives, each with the condition under which it would be the better choice |

**Caps.** A blocking delay or busy-wait in a public function: interface section at most 12.
Parsing or CRC work inside an ISR: state machine section at most 15.

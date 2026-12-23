---
id: assess-fwd-01-driver-and-interface-design
title: "Firmware design 1: Driver and interface design"
type: assessment
domain: embedded
tags: [assessment, firmware-design, drivers, spi, state-machines]
difficulty: 3
status: draft
prerequisites: [tb-4-05-interrupts]
next: [assess-fwd-02-fault-tolerant-firmware-design]
verified: "model-answer header compiled with gcc -std=c11 -Wall -Wextra -Werror -fsyntax-only; no implementation exists; not hardware-tested"
updated: 2026-12-23
---

# Firmware design 1: Driver and interface design

## Purpose

Turn a requirements sheet into a driver design another engineer could implement and test
without asking you questions. No implementation code is written.

**Time limit: 150 minutes, one sitting. Passing score: 70.**

## What is here

| File | Content | Open when |
|---|---|---|
| `written.md` | Requirements sheet, fictional device description, deliverables | After the clock starts |
| `rubric.md` | Scoring, 100 points | After the clock stops |
| `solution/` | Model answer, alternatives, interface header | After you have scored yourself |

## How to use it

Allowed: this sheet, blank paper or a plain editor, the C standard library reference, your own
notes of at most two pages. Not allowed: AI tools, the web, existing driver source code,
`rubric.md` and `solution/` before the clock stops.

Write your answer as Markdown in a directory outside the repository (for example under
`~/.engineering-os/assessment-answers/`), with your C declarations in a `.h` file. Compiling the
header to catch syntax errors is allowed. Score it with the rubric the next day if you can:
distance helps. Recording: [../../README.md](../../README.md).

## Prerequisites

C interfaces (structs, function pointers, `const`), SPI framing, interrupts versus main context,
ring buffers, CRC, state-transition tables.

## How it connects to the rest of Engineering OS

Practises the design step that comes before any driver you write on a real part. The device here
is invented on purpose, so it teaches design without handing you a roadmap project.

## Status

The score is self-assessed, so it does not by itself certify mastery: ask another person to
review your answer when you can. Time limit not calibrated.

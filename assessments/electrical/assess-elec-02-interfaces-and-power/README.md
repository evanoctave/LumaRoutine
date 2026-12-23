---
id: assess-elec-02-interfaces-and-power
title: "Electrical 2: Interfaces and power"
type: assessment
domain: electronics
tags: [assessment, i2c, uart, level-shifting, power]
difficulty: 4
status: draft
prerequisites: [assess-elec-01-circuit-analysis]
next: []
verified: "answer key checked by solution/test_answers.py (ngspice 42 netlists and Python arithmetic); no bench measurement"
updated: 2026-12-23
---

# Electrical 2: Interfaces and power

## Purpose

Show that you can make the electrical decisions a firmware engineer is asked about: will this
bus meet timing, will this level shifter work, will the regulator overheat, how long will the
battery last.

**Time limit: 150 minutes, one sitting. Passing score: 70.**

## What is here

| File | Content | Open when |
|---|---|---|
| `written.md` | Seven problems with all parameters given | After the clock starts |
| `quiz.yaml` | Auto-graded numbers (60 %), contains the key | Never; the tool reads it |
| `rubric.md` | Method and judgement marking (40 %) | After the clock stops |
| `solution/` | Worked solutions, netlists, answer check | After grading |

## How to use it

Allowed: calculator, blank paper, one self-made formula sheet. Not allowed: AI tools,
simulators, the web, books, datasheets (every needed parameter is on the paper), `solution/`.

Work on paper, box the numbers, enter them into the quiz part
(`eng quiz assess-elec-02-interfaces-and-power-quiz`) without checking them, stop the clock,
score with `rubric.md`, then read `solution/`. Recording: [../../README.md](../../README.md).

## Prerequisites

Electrical 1, RC edges, open-drain outputs, logic thresholds, UART framing, linear and switching
regulators at a block level.

## How it connects to the rest of Engineering OS

Evidence for the electronics and interface rows of the
[competency matrix](../../COMPETENCY_MATRIX.md). The same checks belong in every hardware design
review you write.

## Status

Numbers agree with `solution/test_answers.py`. Parts on the paper are generic or fictional; real
limits come from the datasheet of the part you actually use. Time limit not calibrated.

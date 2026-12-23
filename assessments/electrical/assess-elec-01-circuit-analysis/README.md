---
id: assess-elec-01-circuit-analysis
title: "Electrical 1: Circuit analysis"
type: assessment
domain: electronics
tags: [assessment, circuits, thevenin, rc, filters]
difficulty: 3
status: draft
prerequisites: []
next: [assess-elec-02-interfaces-and-power]
verified: "answer key checked by solution/test_answers.py with ngspice 42 on Linux x86-64; no bench measurement"
updated: 2026-12-23
---

# Electrical 1: Circuit analysis

## Purpose

Show that you can predict the voltages, currents and time constants of small DC, transient and
AC circuits by hand, and say how far the idealised model can be trusted.

**Time limit: 120 minutes, one sitting. Passing score: 70.**

## What is here

| File | Content | Open when |
|---|---|---|
| `written.md` | The seven problems | After the clock starts |
| `quiz.yaml` | Auto-graded final numbers (60 %). Contains the key: do not open it | Never; the tool reads it |
| `rubric.md` | Method marking for your written work (40 %) | After the clock stops |
| `solution/` | Full worked solutions, netlists, answer check | After grading |

## How to use it

Allowed: a non-programmable or programmable calculator (arithmetic only), blank paper, one
handwritten A4/letter sheet of formulas you prepared beforehand. Not allowed: AI tools, circuit
simulators, the web, textbooks, this repository's chapters or `solution/`.

1. Start the clock (`eng` if it has an assessment command, otherwise write down start time).
2. Solve all problems on paper, showing equations before numbers. Box final answers.
3. Enter the boxed numbers into the quiz part (`eng quiz assess-elec-01-circuit-analysis-quiz`,
   or compare against `quiz.yaml` answers only after time is up). Enter them without checking them
   against anything.
4. Stop the clock. Then score your paper with `rubric.md`, then read `solution/`.

Record the result as described in [../../README.md](../../README.md).

## Prerequisites

Ohm's law, KCL/KVL, nodal analysis, Thevenin equivalents, first-order RC response, phasors and
ideal op-amp rules. The repository's roadmap context puts the first circuits course (EGEC 203)
in Spring 2027: taking this before studying that material measures a gap, not an ability.

## How it connects to the rest of Engineering OS

It precedes [Electrical 2](../assess-elec-02-interfaces-and-power/README.md) and is evidence for
the electronics rows of the [competency matrix](../../COMPETENCY_MATRIX.md).

## Status

The numeric key agrees with ngspice netlists in `solution/` (run `python3 -m unittest` there).
Component behaviour is idealised and nothing was measured on hardware. The time limit has not
been calibrated against any test taker.

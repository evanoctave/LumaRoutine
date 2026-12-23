---
id: kb-procedure-code-review-checklist
title: "Procedure: review a code change"
type: procedure
domain: meta
tags: [procedure, code-review, checklist]
difficulty: 2
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [review checklist]
sources: [tb-1-12-defensive-c-and-coding-standards]
---

# Procedure: review a code change

## When to use
Reviewing someone else's change, or your own the next day, before it merges. Especially C, C++ and firmware.

## What you need
The diff, the stated purpose, a local checkout that builds. Flash to hardware only with a current-limited supply if the change drives power.

## Decision path
```mermaid
flowchart TD
  A["Change arrives"] --> B{"Purpose clear and small?"}
  B -->|no| C["Ask for split or description"]
  B -->|yes| D{"Builds and tests pass?"}
  D -->|no| E["Return with the output"]
  D -->|yes| F["Read design, then lines"]
  F --> G{"Blocking defect?"}
  G -->|yes| H["Request changes"]
  G -->|no| I["Approve"]
```

## Steps
1. **Read the description.** State in one sentence what should change. If you cannot, stop.
2. **Run it:** clean build with warnings on, tests, sanitizers. Healthy: all pass; a bug fix includes a test that fails without it.
3. **Design first:** right layer, smallest reasonable approach, interface understandable without reading the body ([[coupling-and-cohesion]]).
4. **Errors:** every return value that can fail is handled; resources released on every path; loops on hardware flags have timeouts.
5. **Boundaries:** lengths validated before use, off-by-one at 0, 1, max, max+1; untrusted input checked ([[input-validation]]).
6. **Integers:** signed/unsigned mixing, overflow in `a * b` before widening, shifts by 31 or more on 32-bit types ([[integer-promotion]]).
7. **Memory:** ownership and lifetime stated; no pointer to a dead local; string functions bounded and terminated.
8. **Concurrency:** data shared with interrupts or threads is protected; interrupt handlers short and non-blocking; only interrupt-safe RTOS calls ([[isr-design-rules]]).
9. **Embedded cost:** stack size, allocation, blocking time, flash growth.
10. **Readability:** names, comments that say why, no dead code.
11. **Tests and docs** updated; no secrets committed.
12. **Write comments** that give the problem, a scenario that triggers it, and label severity (blocking or suggestion).

## Healthy result
You can explain what the change does and name the inputs you tried to break it with.

## Common dead ends
- Arguing about formatting a tool could enforce (use a formatter).
- Reviewing 2000 lines in one sitting; ask for smaller pieces.
- Approving because tests pass while never asking what they miss.

## Pitfalls
- Reading only changed lines: the bug is often in a caller that now receives a new value.
- Comments aimed at the person rather than the code.
- Accepting "I will fix it later" without a tracked item.

## Related
[[code-review-principles]], [[testing-pyramid]], [[secure-coding-in-c]], [[gcc-warning-flags]], [[sanitizers]], [[misra-c-overview]]

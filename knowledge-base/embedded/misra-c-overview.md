---
id: kb-misra-c-overview
title: MISRA C Overview
type: note
domain: embedded
tags: [misra, standards, safety]
difficulty: 2
status: draft
prerequisites: [kb-undefined-behavior]
next: [kb-static-analysis-tools]
verified: false
updated: 2026-12-23
aliases: [MISRA]
sources: [tb-4-22-firmware-architecture-patterns]
---

# MISRA C Overview

MISRA C is a set of coding guidelines for the C language, published by the MISRA consortium (originally the Motor Industry Software Reliability Association), intended to reduce undefined, unspecified and implementation-defined behaviour and error-prone constructs in critical systems. It is used well beyond automotive. The editions to know are MISRA C:2012 and its later consolidations (MISRA C:2023 and newer). The document is sold by MISRA; do not rely on summaries for exact wording.

## Structure

| Term | Meaning |
|---|---|
| Rule | Checkable from the source code |
| Directive | Needs information beyond the source (process, design) |
| Mandatory | Must be followed; no deviation |
| Required | Follow, or record a formal deviation |
| Advisory | Recommended |
| Decidable / undecidable | Whether a tool can always determine compliance |

A **deviation** is a documented, justified, approved exception. Claiming compliance means a defined process and evidence, not a clean tool run.

## Examples (MISRA C:2012 numbering)

| Rule | Subject |
|---|---|
| 15.1 | `goto` should not be used (advisory) |
| 15.5 | Single point of exit (advisory) |
| 17.2 | No direct or indirect recursion |
| 21.3 | No standard library dynamic memory functions |

The recurring theme is explicit types: a large group of rules restricts implicit conversions between signedness, width and category.

## Using it as a student

- Enable strict warnings (`-Wconversion -Wshadow`), a static analyzer and sanitizers first; they give much of the learning value for free.
- `cppcheck` offers a MISRA add-on with partial coverage; it is not a compliance certification.
- Read the rationale for each rule you hit; the reason is the transferable part.

## Pitfalls

- Saying "MISRA compliant" because one tool reported nothing.
- Silencing findings with casts, which hides the truncation the rule was pointing at.
- Retrofitting at the end of a project; adopt the subset from the first commit.
- Treating MISRA as proof of correctness. Code can satisfy every rule and implement the wrong behaviour.
- Confusing it with functional safety standards such as ISO 26262 or IEC 61508, which govern the whole development process.

## Related

- [[undefined-behavior]]
- [[implementation-defined-behavior]]
- [[integer-promotion]]
- [[static-analysis-tools]]
- [[gcc-warning-flags]]
- [[safety-critical-mindset]]
- [[secure-coding-in-c]]

---
id: ip-mock-05-c-deep-dive
title: "C deep dive"
type: guide
domain: career
tags: [interview, mock-interview, language-assessment]
difficulty: 4
status: draft
prerequisites: []
next: []
verified: "rendered from the YAML pack by mock_interview.py; content not reviewed by an interviewer"
updated: 2026-12-23
---

# C deep dive

> Interviewer copy: contains what strong answers show. Candidates practising alone should use `mock_interview.py run` instead of reading this page.

Pointers, integer rules, undefined behaviour, memory and two pieces of code.

Format: language assessment. Length: 60 minutes. Source of truth: [mock-05-c-deep-dive.yaml](mock-05-c-deep-dive.yaml) (edit that, then run `render`).

Prepare with chapters: `tb-1-02-pointers-arrays-strings`, `tb-1-04-dynamic-memory-management`, `tb-1-07-undefined-behavior-and-integer-rules`, `tb-1-08-preprocessor-linkage-and-qualifiers`.

## Candidate brief

One hour of C (not C++). Predict behaviour before anyone compiles anything.

## Interviewer setup

Ask for the reason behind every prediction. 'It prints 44' without the rule scores half.

## Script

### Predict the behaviour (minute 0 to 15)

Say: "Tell me what each snippet does and why."

**q1** (`c-language`)

With uint8_t a = 200, b = 100, c = a + b: what are a + b and c?

Strong answer shows:

- a + b is the int 300 after promotion
- c is 44 after conversion to uint8_t, which is well defined

Probes:

- What if the type were int8_t?

**q2** (`c-language`)

int i = -1; unsigned u = 1; what is the value of i < u?

Strong answer shows:

- 0: i is converted to unsigned and becomes UINT_MAX

Probes:

- Which warning flag reports this?

**q3** (`c-language`)

#define SQ(x) x*x. What is SQ(1+2), and what else is wrong with function-like macros?

Strong answer shows:

- Expands to 1+2*1+2, which is 5
- Parenthesise; arguments with side effects may be evaluated twice

Probes:

- Rewrite it as a static inline function and name what changes.

**q4** (`c-language`, bank id `iq-tb-1-01-c-foundations-and-build-process-09`)

Code works at -O0 and fails at -O2. What do you suspect and what do you do?

Strong answer shows:

- Undefined behaviour, a missing volatile, or an uninitialised variable more likely than a compiler bug
- Sanitizers, extra warnings, then reduce to a small case

Probes:

- Give an example where signed overflow lets the compiler remove a check.

### Pointers and memory (minute 15 to 35)

Say: "Now pointers."

**q5** (`c-language`, bank id `iq-tb-1-02-pointers-arrays-strings-02`)

Inside void f(int a[10]), what is sizeof(a), and how should the function be written?

Strong answer shows:

- Size of a pointer: the parameter is adjusted to int *
- Pass the length explicitly

Probes:

- What are the types of a[0] and &a for int a[3][4]?

**q6** (`c-language`, bank id `iq-tb-1-04-dynamic-memory-management-01`)

What is wrong with p = realloc(p, n); ?

Strong answer shows:

- On failure the original block is leaked because p becomes NULL
- Assign to a temporary and check; treat n equal to 0 separately

Probes:

- Who owns the block after your function returns an error?

**q7** (`c-language`, bank id `iq-tb-1-05-structs-unions-layout-endianness-02`)

You receive a binary packet in a byte buffer. Why not cast it to a struct pointer?

Strong answer shows:

- Alignment, padding, endianness and strict aliasing
- Decode field by field or memcpy into aligned objects

Probes:

- Write the big-endian 32-bit read.

### Coding (minute 35 to 55)

Say: "Write both. Say how you would test them."

**q8** (`c-language`, bank id `iq-tb-1-02-pointers-arrays-strings-04`)

Implement memmove.

Strong answer shows:

- Copies through unsigned char pointers
- Chooses direction by overlap; notes that comparing unrelated pointers is not defined by the standard and mentions uintptr_t as the usual implementation-level answer
- Returns dest, handles n equal to 0

Probes:

- Why can it not call memcpy?

**q9** (`c-language`)

Write `int parse_u16(const char *s, uint16_t *out)` that accepts only a whole decimal
string in range and returns 0 on success, -1 otherwise.

Strong answer shows:

- Rejects empty, sign, spaces, trailing characters and values above 65535
- Detects overflow before it happens; leaves out untouched on failure

Probes:

- How does strtoul treat a leading minus sign?

### Wrap-up (minute 55 to 60)

Say: "Questions for me?"

**q10** (`c-language`)

Name one C habit you follow to avoid a class of bug, and the bug.

Strong answer shows:

- A specific habit tied to a specific failure

## Scoring sheet

Score 1 to 5. Result = sum of (weight x score / 5).

| Criterion | Weight | 5 looks like | 1 looks like | Score |
|---|---|---|---|---|
| Language rules | 30 | States the rule, separates undefined from implementation-defined | Trial-and-error reasoning | |
| Memory and pointers | 25 | Clear ownership and lifetime | Confuses arrays and pointers | |
| Code correctness | 30 | Both functions correct on edges | Fails basic cases | |
| Testing and communication | 15 | Lists boundary tests unprompted | No testing | |

## Debrief template

- Date, mode (friend or recorded), interviewer:
- Weighted result:
- Best moment:
- Weakest answer, and the correct answer in your own words:
- Which rule did you get wrong? Write a program that demonstrates it.
- Compile both functions with sanitizers and add the tests you named.
- Chapter or lab to revisit, with a date:

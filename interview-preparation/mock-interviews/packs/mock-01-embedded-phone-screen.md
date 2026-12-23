---
id: ip-mock-01-embedded-phone-screen
title: "Embedded firmware intern: phone screen"
type: guide
domain: career
tags: [interview, mock-interview, phone-screen]
difficulty: 2
status: draft
prerequisites: []
next: []
verified: "rendered from the YAML pack by mock_interview.py; content not reviewed by an interviewer"
updated: 2026-12-23
---

# Embedded firmware intern: phone screen

> Interviewer copy: contains what strong answers show. Candidates practising alone should use `mock_interview.py run` instead of reading this page.

Breadth check: can you explain fundamentals aloud, clearly, without a screen to lean on?

Format: phone screen. Length: 30 minutes. Source of truth: [mock-01-embedded-phone-screen.yaml](mock-01-embedded-phone-screen.yaml) (edit that, then run `render`).

Prepare with chapters: `tb-1-05-structs-unions-layout-endianness`, `tb-1-06-bit-manipulation`, `tb-4-03-memory-mapped-io-and-registers`, `tb-4-05-interrupts-and-exceptions`.

## Candidate brief

30 minute call. Camera optional, one shared text editor for a single short function.

## Interviewer setup

Keep a brisk pace. Do not teach. If an answer stalls for 30 seconds, offer one hint, note it
on the sheet, and move on.

## Script

### Introduction (minute 0 to 3)

Say: "Thanks for joining. I will ask some fundamentals, you will write one small function, and you can ask me questions at the end."

**q1** (`behavioral`)

Give me the two-minute version of who you are and what you want to work on.

Strong answer shows:

- Under two minutes: degree and expected graduation, one or two relevant things actually built, the kind of work wanted
- Ends on why embedded, with a concrete reason

Probes:

- Which part of that did you do yourself?

### C fundamentals (minute 3 to 13)

Say: "Some C questions. Short answers are fine; say when you are unsure."

**q2** (`embedded`, bank id `iq-tb-4-03-memory-mapped-io-and-registers-02`)

Why must a pointer to a hardware register be volatile, and what does volatile not guarantee?

Strong answer shows:

- Each access in the source must happen; the compiler may not cache, merge or drop it
- No atomicity, and no ordering against non-volatile accesses or hardware memory barriers

Probes:

- Is counter++ on a volatile variable safe between an ISR and main?

**q3** (`c-language`, bank id `iq-tb-1-03-memory-model-stack-heap-static-06`)

What are the two meanings of static in C?

Strong answer shows:

- Block scope: static storage duration, value persists between calls
- File scope: internal linkage, not visible to other translation units

Probes:

- When is a static local zero-initialised, and by whom on a microcontroller?

**q4** (`c-language`, bank id `iq-tb-1-05-structs-unions-layout-endianness-01`)

A struct holds a char, an int, then a char. Why is its size usually 12, and how would you shrink it?

Strong answer shows:

- Padding to align the int, plus tail padding so arrays stay aligned
- Reorder to int, char, char for a size of 8 on a typical 32-bit ABI

Probes:

- Why not just mark it packed?

### Embedded fundamentals (minute 13 to 23)

Say: "Now some hardware-facing questions."

**q5** (`embedded`)

Compare polling and interrupts. When would you deliberately choose polling?

Strong answer shows:

- Polling: simple and predictable, wastes cycles, latency bounded by loop time
- Interrupts: low latency and allows sleep, adds shared-state and priority hazards
- Polling when events are very frequent, timing is fixed, or during bring-up

Probes:

- What goes wrong if an ISR takes longer than the interrupt period?

**q6** (`embedded`, bank id `iq-tb-4-04-gpio-04`)

A button on a GPIO sometimes registers two or three presses. What is happening and what do you do?

Strong answer shows:

- Mechanical contact bounce over milliseconds
- Time-based debounce in software, or an RC filter with a Schmitt input
- Does not put a delay loop inside the ISR

Probes:

- Sketch the debounce logic driven by a 1 ms tick.

**q7** (`embedded`)

Name the differences between UART, SPI and I2C that would decide which you use.

Strong answer shows:

- Wires, clocked or not, addressing, speed, point to point or bus
- I2C is open-drain with pull-ups; SPI needs a chip select per device; UART needs matching baud rates

Probes:

- You have six sensors and three free pins. Which bus?

### Short coding (minute 23 to 27)

Say: "Write this in the shared editor and talk while you do it."

**q8** (`c-language`)

Write `uint32_t set_field(uint32_t reg, unsigned pos, unsigned width, uint32_t value)`
that replaces the `width`-bit field starting at bit `pos` with `value`.

Strong answer shows:

- Builds a mask, clears the field, ORs in the masked shifted value
- Asks about or handles width equal to 32 (shifting a 32-bit value by 32 is undefined)
- Uses unsigned constants

Probes:

- What does your function do for width 32?
- Name three test cases.

### Your questions (minute 27 to 30)

Say: "What would you like to ask me?"

**q9** (`behavioral`)

What questions do you have?

Strong answer shows:

- Two specific questions about the work, the team or how interns are supported
- Nothing that a public job posting already answers

## Scoring sheet

Score 1 to 5. Result = sum of (weight x score / 5).

| Criterion | Weight | 5 looks like | 1 looks like | Score |
|---|---|---|---|---|
| C fundamentals | 30 | Correct, precise, knows the limits of each statement | Guesses or recites keywords | |
| Embedded fundamentals | 30 | Links behaviour to hardware and names trade-offs | Definitions only | |
| Coding | 20 | Correct including edges, narrated | Does not compile in principle or silent | |
| Communication | 20 | Concise, structured, admits gaps | Rambles or bluffs | |

## Debrief template

- Date, mode (friend or recorded), interviewer:
- Weighted result:
- Best moment:
- Weakest answer, and the correct answer in your own words:
- Which answer took longest to start, and what would the first sentence be next time?
- Which term did you use that you could not have defined if asked?
- Chapter or lab to revisit, with a date:

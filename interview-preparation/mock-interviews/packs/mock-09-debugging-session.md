---
id: ip-mock-09-debugging-session
title: "Live debugging session: the telemetry receiver"
type: guide
domain: career
tags: [interview, mock-interview, debugging-interview]
difficulty: 3
status: draft
prerequisites: []
next: []
verified: "rendered from the YAML pack by mock_interview.py; content not reviewed by an interviewer"
updated: 2026-12-23
---

# Live debugging session: the telemetry receiver

> Interviewer copy: contains what strong answers show. Candidates practising alone should use `mock_interview.py run` instead of reading this page.

A real broken C program with two planted bugs. You are scored on method as much as on the fix.

Format: debugging interview. Length: 45 minutes. Source of truth: [mock-09-debugging-session.yaml](mock-09-debugging-session.yaml) (edit that, then run `render`).

Prepare with chapters: `tb-1-07-undefined-behavior-and-integer-rules`, `tb-3-09-debugging-tools-and-methodology`, `tb-4-10-uart`.

## Candidate brief

45 minutes. Work in a copy of mock-interviews/debugging-exercise/ and read its README first.
Narrate what you believe, what you will check and what you learned. Tools of your choice.

## Interviewer setup

Read debugging-exercise/solution/README.md beforehand. Do not open it in front of the
candidate. Hints, in order, only after 5 minutes without progress: (1) roughly how many bytes
had arrived when it stopped working? (2) what type are head and tail? For the second bug:
what state survives a rejected frame?

## Script

### Briefing (minute 0 to 3)

Say: "Here is the bug report. 100 frames are sent, one is damaged. You should see 99 good and 1 bad."

**q1** (`debugging`)

Before running anything: what questions do you have about the report?

Strong answer shows:

- Asks what is observed, whether it is deterministic, what changed, whether bytes are reported dropped

### Reproduce (minute 3 to 10)

Say: "Reproduce it and describe the symptom precisely."

**q2** (`debugging`)

Run `make run`. What exactly is wrong, and when does it start?

Strong answer shows:

- Good count stops at 31 between frames 30 and 39, bad stays 0, dropped stays 0
- Converts that into a byte count (about 8 bytes per frame) and notices it is near 256

Probes:

- What does dropped=0 tell you, and what does it not?

### First bug (minute 10 to 25)

Say: "Find it. Tell me your hypothesis before each experiment."

**q3** (`debugging`)

Locate the cause of the stall and fix it.

Strong answer shows:

- Narrows to ring or parser with evidence (count bytes pushed and popped)
- Identifies uint8_t promotion to int making the difference negative
- Fix converts the difference to uint8_t; explains why the ring size must divide 256

Probes:

- Why did no compiler warning fire?
- Would AddressSanitizer find this?

### Second bug (minute 25 to 35)

Say: "Run it again."

**q4** (`debugging`)

What is wrong now, and why was it invisible before?

Strong answer shows:

- After the damaged frame every frame is rejected
- Checksum state is only reset on success; initialise it at the start of each frame
- It was hidden because the stall happened before frame 70

Probes:

- What general design rule prevents this?

### Prevention (minute 35 to 42)

Say: "Make sure it cannot come back."

**q5** (`debugging`)

Which tests would you add, and what would change if ring_push really ran in an interrupt?

Strong answer shows:

- Ring test across index wrap; bad frame followed by good frame
- volatile or atomics on the shared indices, data written before the index is published

Probes:

- How would you find this on a board with no printf?

### Wrap-up (minute 42 to 45)

Say: "Summarise the two bugs as you would in a bug tracker."

**q6** (`behavioral`)

Give me the summary: symptom, root cause, fix, how verified.

Strong answer shows:

- Four short, accurate sentences per bug

## Scoring sheet

Score 1 to 5. Result = sum of (weight x score / 5).

| Criterion | Weight | 5 looks like | 1 looks like | Score |
|---|---|---|---|---|
| Reproduction and observation | 20 | Precise symptom before reading code | Edits code immediately | |
| Hypothesis-driven search | 35 | Each experiment can disprove something | Random edits and prints | |
| Root cause and fix | 25 | Both fixed and explained | Symptom patched | |
| Verification and prevention | 10 | Re-runs, adds tests | Stops at first green | |
| Narration | 10 | A listener could take over at any point | Silent | |

## Debrief template

- Date, mode (friend or recorded), interviewer:
- Weighted result:
- Best moment:
- Weakest answer, and the correct answer in your own words:
- How long before your first written hypothesis?
- Which tool would have shortened the search?
- Chapter or lab to revisit, with a date:

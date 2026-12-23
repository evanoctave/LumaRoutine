---
id: ip-mock-07-rtos-concurrency
title: "RTOS and concurrency"
type: guide
domain: career
tags: [interview, mock-interview, technical-on-site]
difficulty: 4
status: draft
prerequisites: []
next: []
verified: "rendered from the YAML pack by mock_interview.py; content not reviewed by an interviewer"
updated: 2026-12-23
---

# RTOS and concurrency

> Interviewer copy: contains what strong answers show. Candidates practising alone should use `mock_interview.py run` instead of reading this page.

Scheduling, synchronisation primitives, ISR hand-off, priority inversion and schedulability.

Format: technical on-site. Length: 60 minutes. Source of truth: [mock-07-rtos-concurrency.yaml](mock-07-rtos-concurrency.yaml) (edit that, then run `render`).

Prepare with chapters: `tb-4-17-rtos-fundamentals-and-freertos`, `tb-4-05-interrupts-and-exceptions`, `tb-6-02-processes-and-threads`, `tb-6-03-scheduling`.

## Candidate brief

One hour. FreeRTOS names are fine; equivalents from any RTOS are accepted.

## Interviewer setup

Draw timelines. Ask 'show me the interleaving' whenever a race is claimed.

## Script

### Basics (minute 0 to 12)

Say: "Start with the scheduler."

**q1** (`rtos`)

What states can a task be in, and what moves it between them?

Strong answer shows:

- Running, ready, blocked, suspended
- A blocked task uses no CPU; events or timeouts make it ready; priority decides what runs

Probes:

- What does a context switch save?

**q2** (`rtos`)

Mutex, binary semaphore, counting semaphore, queue: when do you use each?

Strong answer shows:

- Mutex for ownership with priority inheritance
- Semaphore for signalling or counting resources
- Queue to move data

Probes:

- Why can a mutex not be given from an ISR?

### Failure modes (minute 12 to 30)

Say: "Now things go wrong."

**q3** (`rtos`)

Draw a timeline of priority inversion with three tasks and give two fixes.

Strong answer shows:

- Low holds the lock, high blocks on it, medium preempts low and so delays high without bound
- Priority inheritance or priority ceiling; also short critical sections or a single owner task

Probes:

- Does priority inheritance prevent deadlock?

**q4** (`rtos`)

Task A locks X then Y; task B locks Y then X. Show the deadlock and prevent it.

Strong answer shows:

- Each holds one and waits for the other
- Global lock order, or take with timeout and back off, or one lock

Probes:

- Name the four conditions for deadlock.

**q5** (`rtos`)

How should a UART receive interrupt hand data to a task?

Strong answer shows:

- Short ISR, queue or stream buffer or task notification using the FromISR call
- Request a context switch if a higher priority task woke
- Interrupt priority must be one the kernel allows to call its API

Probes:

- What happens if the queue is full?

### Schedulability (minute 30 to 42)

Say: "Numbers now. Fixed priorities, rate monotonic, deadlines equal periods."

**q6** (`rtos`)

Tasks (period, cost in ms): (10, 4), (20, 6), (50, 14). Do they all meet their deadlines?

Strong answer shows:

- Utilisation 0.98, above the three-task bound of about 0.78, so the bound test is inconclusive
- Response time analysis of the third task passes 50 ms (reaches 52), so it misses

Probes:

- Which change would you make first?
- What does the bound ignore?

### Coding (minute 42 to 55)

Say: "Pseudocode with real API names is fine."

**q7** (`rtos`)

Write a task that samples every 10 ms without drift and sends readings to a logging task that may stall.

Strong answer shows:

- Periodic delay relative to the last wake time, not a relative delay
- Bounded queue send with zero or short timeout, drop counter, explicit policy when full
- Sizes the stack and says how to check its high-water mark

Probes:

- Where is jitter coming from?

### Wrap-up (minute 55 to 60)

Say: "Questions for me?"

**q8** (`rtos`)

When would you not use an RTOS?

Strong answer shows:

- Few simple jobs, very tight memory, or hard timing handled entirely by hardware and interrupts

## Scoring sheet

Score 1 to 5. Result = sum of (weight x score / 5).

| Criterion | Weight | 5 looks like | 1 looks like | Score |
|---|---|---|---|---|
| Primitives and scheduling | 25 | Picks the primitive for a stated reason | Mutex for everything | |
| Failure-mode reasoning | 30 | Produces the interleaving | Names the term only | |
| Real-time analysis | 20 | Computes and interprets correctly | No method | |
| Design and code | 25 | Bounded, drift-free, observable | Unbounded waits | |

## Debrief template

- Date, mode (friend or recorded), interviewer:
- Weighted result:
- Best moment:
- Weakest answer, and the correct answer in your own words:
- Redo the response-time iteration by hand.
- Which of your blocking calls had no timeout?
- Chapter or lab to revisit, with a date:

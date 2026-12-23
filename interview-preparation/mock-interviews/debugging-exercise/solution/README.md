---
id: ip-mock-debugging-exercise-solution
title: "Solution: the telemetry receiver that stops counting (interviewer only)"
type: doc
domain: debugging
tags: [interview, debugging, solution]
updated: 2026-12-23
---

# Solution (interviewer only)

## Purpose

Root cause of both planted bugs, for scoring and for the debrief.

## What is here

| File | Role |
|---|---|
| `telemetry.c` | Fixed source |

## How to use it

Run `make solution-test` in the parent directory.

**Bug 1 (visible first): ring count is wrong after the index wraps.** `head` and `tail` are
`uint8_t`. In `r->head - r->tail` both are promoted to `int`, so once `head` wraps past 255
while `tail` has not, the result is negative (for example 2 - 252 = -250). `ring_pop` sees
`<= 0` and reports empty; `ring_push` never sees "full", so it silently overwrites unread data,
and `dropped` stays 0. Data flows again only while `head > tail`. Fix: convert the difference
back to the index type, `(uint8_t)(r->head - r->tail)`. This is valid because `RING_SIZE` is a
power of two no larger than 128, which divides 256.

**Bug 2 (hidden behind bug 1): checksum state leaks across frames.** `sum` is cleared only when
a frame is accepted, and `WAIT_LEN` adds to it instead of initialising it. After one rejected
frame every later frame starts from a stale sum and is rejected (until the stale value happens
to be 0 mod 256). Fix: `p->sum = byte;` in `WAIT_LEN`. Per-frame state belongs at the start of
a frame, not at one of the exits.

**How to find them.** Print `good`, `bad` and `dropped` over time (already done): the stall
begins between frames 30 and 39, about 256 bytes in. That number points at an 8-bit index. In
gdb, break where `ring_pop` returns 0 and print `r->head`, `r->tail`. After fixing bug 1 the
counters show `bad` rising after frame 70, the damaged one: look for state that survives it.

**Sanitizers stay silent** on both: nothing here is undefined behaviour or an out-of-bounds
access. A strong candidate notices that and does not rely on them.

**Prevention.** Unit test the ring across at least one index wrap; test a bad frame followed by
a good one; consider `-Wconversion` (it does not flag bug 1, because the `int` return type
matches the promoted expression).

**Follow-up on real hardware.** With `ring_push` in an ISR, `head` is written only by the ISR
and `tail` only by the main loop. The accesses must still be made visible to the compiler
(`volatile` or C11 atomics), and the data store must be ordered before the index update.

## Prerequisites

Finish the exercise first.

## How it connects to the rest of Engineering OS

Used by [mock pack 09](../../packs/mock-09-debugging-session.md).

## Status

`make solution-test` passed on Linux x86-64 on 2026-12-23. Not hardware-tested.

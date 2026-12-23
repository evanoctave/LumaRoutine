---
id: dbg-008-trace-recorder-never-recovers-readme
title: "The trace recorder that never recovers"
type: challenge
domain: debugging
tags: [memory-leak, heap, servo-drive, gdb, fault-injection, c]
difficulty: 3
status: draft
verified: "broken tree: make test fails, make run shows the symptom; with solution/ applied make test passes (gcc 13.3 and clang 18.1, and SAN=1, Linux x86-64). Host simulation only, no drive hardware involved; not run on macOS."
updated: 2026-12-23
---

# The trace recorder that never recovers

## Scenario

You maintain the firmware of a servo drive. Commissioning engineers tune the current loop with
a "scope" page in the PC tool: the drive records one sample per control cycle (8 kHz) into its
diagnostics heap (256 KiB, shared with the event log), then the tool downloads the block.

Ticket from field service, forwarded to you:

> Tuning a press feeder, third capture of the day. I forgot to press Stop and went to look at
> the mechanics. When I came back the tool said "out of trace memory". Fair enough, I left it
> running. But after that even my normal captures fail, the ones that worked five minutes
> earlier, and it gets worse: shorter and shorter ones fail, then nothing records at all.
> Power-cycling the drive fixes it until the next time somebody does the same thing.
> The event log stopped taking entries around then too.

A colleague's note on the ticket: "Running out during an endless capture is expected and the
tool reports it correctly. Ran normal captures on the bench all afternoon, heap usage is flat.
Suspect the PC tool is not sending Stop. Can we just make the diagnostics heap bigger?"

The recorder's contract is in `include/trace.h`. It builds and runs on your PC.

## What you observe

```
$ make run
diagnostics heap: 262144 bytes
capture   samples  result                             heap used
      1      2000  ok                                     16432
      2      6000  ok                                     16432
      3     50000  OUT OF TRACE MEMORY at sample 8193    131120
      4      6000  OUT OF TRACE MEMORY at sample 4097    196656
      5      6000  OUT OF TRACE MEMORY at sample 2049    229424
      6      6000  OUT OF TRACE MEMORY at sample 1025    245808
      7      2000  OUT OF TRACE MEMORY at sample 513     254000
      8      2000  OUT OF TRACE MEMORY at sample 257     258096
      9      1000  OUT OF TRACE MEMORY at sample 1       258096
     10       400  OUT OF TRACE MEMORY at sample 1       258096
     11      2000  OUT OF TRACE MEMORY at sample 1       258096
```

`make test` ends with a failure count and exit status 2.

## Your task

Find out why the drive does not recover after an over-long capture, and repair it so that
`make test` exits 0. A capture that does not fit may still be lost; everything after it must
behave as if it had never happened.

## Rules

- You may edit `src/trace.c`.
- Do not edit `tests/`, `kit/`, `tools/`, `include/` or the `Makefile`. Enlarging the heap is
  not a fix.
- No help from an AI. `hints.md` exists; open one hint at a time.
- `solution/` is for afterwards.

## How to run

```
make                          # build into build/
make run                      # replay the session from the ticket
make test                     # exit status 0 only when the defect is fixed
make clean
make clean && make SAN=1 test # AddressSanitizer + UBSan build
build/scope_session 2000 50000 2000   # your own sequence of capture lengths
```

Host only (Linux or macOS, gcc or clang). Memory comes from `kit/memtrack.h`, a counting
wrapper around the C heap; its quota plays the part of the 256 KiB diagnostics heap. Read that
header before you start.

## What you will practise

- Testing a program's behaviour after a resource runs out, not only before.
- Using counters and a live-block dump to measure what is retained.
- Stopping a debugger at the one interesting call out of thousands.
- Fault injection: making every allocation fail, one at a time.

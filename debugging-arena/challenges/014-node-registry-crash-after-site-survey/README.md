---
id: dbg-014-node-registry-crash-after-site-survey-readme
title: "The registry that dies two nodes after the survey"
type: challenge
domain: debugging
tags: [c, parsing, memory-pool, free-list, gdb, watchpoint]
difficulty: 4
status: draft
verified: "broken tree: make run segfaults, make test fails; reference solution: make test passes; gcc and clang on Linux x86-64, also SAN=1. Not run on macOS."
updated: 2026-12-23
---

# The registry that dies two nodes after the survey

## Scenario

A sensor gateway keeps a registry of the radio nodes that are on the network. Nodes announce
themselves with a name, a location and a firmware version. The registry stores one record per
node in a fixed-block pool (`src/pool.c`), because the same code runs on the gateway without a
heap.

Field report:

> The gateway daemon restarted three times during the site survey on Tuesday. The last thing in
> the log before each crash was an ordinary announce or leave from a node that had worked all
> morning. We captured the management frames and can reproduce it on a PC with the capture.
> We suspected the handheld of sending a torn frame, but every frame in the capture parses.
> Removing the node named in the last log line does not help; it just crashes on another one.

## What you observe

```
$ make run
build/noderegd data/survey.cap
frame  1 ( 50 bytes): ok
frame  2 ( 52 bytes): ok
frame  3 ( 42 bytes): ok
frame  4 ( 39 bytes): ok
frame  5 (270 bytes): ok
frame  6 ( 37 bytes): ok
make: *** [Makefile:32: run] Segmentation fault
```

`make test` fails.

## Your task

Find why the daemon crashes and repair it so that the registry behaves as `include/registry.h`
describes for every frame a node can send.

## Rules

- You may edit `src/registry.c`, `src/pool.c` and `src/main.c`.
- Do not edit the headers, the capture, the tests or the Makefile.

## How to run

```
make            # build
make run        # replay the capture
make test       # the checks
make SAN=1 run  # sanitizer build (run make clean first)
make clean
```

## What you will practise

- Working backwards from a crash whose location is innocent.
- Watching a data structure's internal pointers with hardware watchpoints.
- Recognising the limits of sanitizers with custom allocators.

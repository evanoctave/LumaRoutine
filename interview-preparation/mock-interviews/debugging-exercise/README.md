---
id: ip-mock-debugging-exercise
title: "Debugging exercise: the telemetry receiver that stops counting"
type: doc
domain: debugging
tags: [interview, debugging, ring-buffer, c]
updated: 2026-12-23
---

# Debugging exercise: the telemetry receiver that stops counting

## Purpose

The broken program used by [mock pack 09](../packs/mock-09-debugging-session.md). If you are
the candidate, read only this page and the source files here. Do not open `solution/` or the
pack before the session.

**Bug report.** A device streams 100 sensor frames. Exactly one frame is damaged in transit, so
the receiver should count 99 good and 1 bad. In the field it counts far fewer good frames and
never reports the bad one. No bytes are reported as dropped.

## What is here

| File | Role |
|---|---|
| `telemetry.h` | Frame format, ring buffer and parser types |
| `telemetry.c` | The code under investigation |
| `main.c` | Host harness that plays the part of the UART and checks the counts |
| `Makefile` | `make run`, `make test`, `make SAN=1 test`, `make clean` |
| `solution/` | Root cause and fixed source (interviewer only) |

## How to use it

```sh
make run        # reproduce the symptom
make test       # exit status 0 only when the counts are right
```

Copy the directory to a scratch location first (`cp -r . "$(mktemp -d)"`) so that the exercise
stays broken for next time. You may edit `telemetry.c` and add prints or a debugger. Do not
edit `main.c` to change what is expected. Time limit in a mock: 45 minutes.

## Prerequisites

A C11 compiler and `make`. gdb or lldb are optional. No hardware.

## How it connects to the rest of Engineering OS

Chapters `tb-1-07-undefined-behavior-and-integer-rules` (integer promotion),
`tb-4-10-uart` and `tb-3-09-debugging-tools-and-methodology`. Method:
[talking through debugging](../../guides/talking-through-debugging.md).

## Status

Built and run on Linux x86-64 with `cc -std=c11 -Wall -Wextra -Wpedantic -Werror` on
2026-12-23: `make test` fails on the shipped code and `make solution-test` passes; the fixed
version also passes with `SAN=1` and with `CC=clang`. Not built on macOS or arm64. It is a host
simulation: no interrupt actually runs, and nothing was tested on a microcontroller.

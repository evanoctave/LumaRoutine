---
id: dbg-001-can-log-decoder-tuesday-capture-readme
title: "The CAN log decoder that dies on Tuesday's capture"
type: challenge
domain: debugging
tags: [segfault, gdb, backtrace, can, cli-tool]
difficulty: 1
updated: 2026-12-23
---

# The CAN log decoder that dies on Tuesday's capture

## Scenario

The drive test bench has a small command-line tool, `candecode`, that turns raw `candump -L`
logs into readable lines (`BATTERY voltage=48.00 V ...`). A colleague wrote it in October; it has
decoded every capture from rig A since then and nobody has touched it.

On Tuesday 1 December the first capture from the new rig B came in. The hand-over note you got:

> candecode crashes on the rig B log. Prints the first dozen lines, then "Segmentation fault".
> Same binary still decodes all the rig A logs. I opened the rig B file in an editor and it
> looks like any other candump log to me - same format, same interface name. I rebuilt from a
> clean checkout, no change. I am out until Thursday; the test report needs the decoded rig B
> data. Both logs are in `data/`.

The tool is three small modules: a line parser (`src/candump.c`), the message database
(`src/msgdb.c`, typed in by hand from the bus specification) and the decoder (`src/decode.c`).
Their contracts are documented in `include/`.

## What you observe

```console
$ make run-ok
build/candecode data/rigA-2026-11-24.log
1763974800.102  MOTOR_SETPOINT  speed=0 rpm  enable=1
1763974800.104  MOTOR_STATUS    speed=0 rpm  current=0.80 A  temp=31 degC  fault=0
...
1763974801.104  MOTOR_STATUS    speed=1460 rpm  current=6.64 A  temp=33 degC  fault=0
frames:          33
decoded:         33
unknown ids:     0
short frames:    0
malformed lines: 0

$ make run
build/candecode data/rigB-2026-12-01.log
1764583200.105  MOTOR_SETPOINT  speed=0 rpm  enable=1
1764583200.107  MOTOR_STATUS    speed=0 rpm  current=0.80 A  temp=31 degC  fault=0
...
1764583200.470  MOTOR_STATUS    speed=502 rpm  current=2.81 A  temp=32 degC  fault=0
1764583200.471  BATTERY         voltage=48.08 V  current=-2.8 A  soc=87.0 %
make: *** [Makefile:41: run] Segmentation fault
```

(Your shell may add `(core dumped)`. If you pipe the output into a file or `less`, the decoded
lines before the crash disappear as well - that is standard output buffering, not a second bug.)

`make test` fails: three of the seven cases are killed by a signal.

## Your task

1. Find out **exactly where** the program dies and **why** - which line, which variable, which
   value, and what in the rig B log makes it different. Use a debugger; do not guess from the
   source first. This challenge is the warm-up for the tools the later ones need.
2. Fix the defect so that the tool behaves as the header files in `include/` document.
3. `make test` must pass, and `make run` must decode the whole rig B log.

Write down, before you look at the solution: the faulting source line, the value of the
pointer involved, and the one fact about the bus that the code forgot.

## Rules

- You may edit the files under `src/`.
- Do not edit `tests/`, `include/`, the `Makefile` or the logs in `data/`.
- The fix is small. If you find yourself rewriting a module, step back.

## How to run

```console
$ make            # build build/candecode
$ make run        # reproduce the crash
$ make run-ok     # the capture that works
$ make test       # 0 only when the defect is fixed
$ make SAN=1 run  # the same run under AddressSanitizer + UBSan (build-san/)
$ gdb --args build/candecode data/rigB-2026-12-01.log
```

Needs a C11 compiler and make; gdb (or lldb on macOS) for the investigation. Builds with gcc
and clang on Linux and macOS.

## What you will practise

- Getting from "Segmentation fault" to a source line with `run`, `bt`, `frame`, `print`.
- Reading a fault address and relating it to a structure layout.
- Reading an AddressSanitizer SEGV report.
- Checking a function against the contract written in its header.

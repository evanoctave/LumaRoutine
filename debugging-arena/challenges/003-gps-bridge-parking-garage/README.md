---
id: dbg-003-gps-bridge-parking-garage-readme
title: "The tracker that dies in the parking garage"
type: challenge
domain: debugging
tags: [segfault, gdb, backtrace, nmea, gps, parser]
difficulty: 3
updated: 2026-12-23
---

# The tracker that dies in the parking garage

## Scenario

A small vehicle tracker reads NMEA sentences from its GPS receiver and turns them into compact
uplink records. The parser and record writer (`src/nmea.c`, `src/bridge.c`) also build as a
host tool, `gpsbridge`, which replays a serial capture.

Field report, Tuesday 8 December:

> Van 3 stops reporting whenever it is parked underground. The watchdog restarts the tracker,
> it dies again, and this repeats until the van drives out. It survived a whole day on the
> bench by the window on Monday. First suspicion was the power supply (the van was idling, then
> off) - swapped it, no change. Second suspicion was a corrupted serial line in the garage, but
> every line in the capture I took has a correct checksum. Capture attached:
> `data/garage-2026-12-08.nmea`. The server team also asks why they never see any "alive but
> no position" records from any tracker.

## What you observe

```console
$ make run-ok
build/gpsbridge data/bench-window-2026-12-07.nmea
...

$ make run
build/gpsbridge data/garage-2026-12-08.nmea
POS 164207 48.117300 11.516667 alt=545.4 sats=9 q=1
VEL 164207 speed=18.0 course=84.4 date=081226
...
POS 164214 48.117830 11.520637 alt=543.3 sats=4 q=1
VEL 164214 speed=5.4 course=84.4 date=081226
make: *** [Makefile:41: run] Segmentation fault
```

If you redirect the output to a file or pipe, the records before the crash vanish as well
(buffered standard output).

`make test` fails: some cases crash and others report wrong values.

## Your task

1. Find where the program dies, and then why the value that kills it is what it is. The top of
   the backtrace is not the answer.
2. Fix the defect so the parser does what `include/nmea.h` documents.
3. `make test` must pass and `make run` must process the whole capture.

Before you open the solution, write down which input property triggers the crash, and whether
the crash is the only wrong behaviour that the same defect can produce.

## Rules

- You may edit the files under `src/`.
- Do not edit `tests/`, `include/`, the `Makefile` or the captures.

## How to run

```console
$ make            # build build/gpsbridge
$ make run        # reproduce the crash
$ make run-ok     # the capture that works
$ make test       # 0 only when the defect is fixed
$ make SAN=1 run  # under AddressSanitizer + UBSan (build-san/)
$ gdb --args build/gpsbridge data/garage-2026-12-08.nmea
```

Needs a C11 compiler and make; gdb or lldb for the investigation. Linux and macOS, gcc or clang.

## What you will practise

- Walking a backtrace out of C library frames into your own code.
- Inspecting local variables and buffers in a chosen frame.
- Reading a library function's specification against the data format it is used on.
- Recognising a fix that silences a crash and leaves the output wrong.

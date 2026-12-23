---
id: dbg-013-pump-station-checksum-errors-readme
title: "Checksum errors from one pump station"
type: challenge
domain: debugging
tags: [c, strings, telemetry, ring-buffer, gdb, sanitizers]
difficulty: 3
status: draft
verified: "broken tree: make test fails; reference solution: make test passes; gcc and clang on Linux x86-64, also SAN=1. Not run on macOS."
updated: 2026-12-23
---

# Checksum errors from one pump station

## Scenario

A telemetry gateway reports readings from pump station PS07 to the control room as short text
sentences over a radio modem. `src/uplink.c` formats each reading and keeps it in a ring of
fixed-size slots until the modem takes it. `src/main.c` is a host simulation of the station's
reporting cycle, including the receiver's check.

Hand-over note from the commissioning engineer:

> Since we brought PS07 online, the control room logs checksum errors from it every reporting
> cycle. It is always the same measurement that is missing on the trend screen (inlet
> pressure). Readings from the other sensors arrive fine. The modem vendor swapped the modem
> and antenna: no change. Yesterday someone also noticed that the gateway's `queued` statistics
> counter shows a number in the hundreds of thousands, although it has been up for a minute.
> I do not know whether that is related.

## What you observe

```
$ make run
cycle 1
  rx ok   $GWTLM,PS07,12.500,l/s,A,FLOW*16\r\n
  rx ok   $GWTLM,PS07,2.310,m,A,WET_WELL_LEVEL*6D\r\n
  rx ok   $GWTLM,PS07,14.820,A,A,PUMP1_CURRENT*43\r\n
  rx BAD  $GWTLM,PS07,-0.412,bar,A,INLET_PRESSURE_AF\x00\x00\x00\x00\x00\x00;\x00\x00\x00\x00\x00\x00\x001\r\n
  stats: queued=4 sent=4 dropped=0 truncated=0
cycle 2
  ...
  stats: queued=658741 sent=8 dropped=0 truncated=0
```

The exact garbage bytes can differ between compilers. `make test` fails.

## Your task

Find the cause of both symptoms and repair the gateway so that every sentence it sends follows
the contract in `include/uplink.h` and its statistics stay correct.

## Rules

- You may edit `src/uplink.c` and `src/main.c`.
- Do not edit the header, the tests or the Makefile.
- Renaming the channel on site is not a fix: installers type whatever label they like.

## How to run

```
make            # build
make run        # the simulation
make test       # the checks
make SAN=1 test # the same with AddressSanitizer and UndefinedBehaviorSanitizer
make clean
```

Run `make clean` when you switch between `SAN=1` and a normal build.

## What you will practise

- Following a corrupted counter back to the instruction that wrote it.
- Reading a library function's contract instead of guessing what it returns.
- Knowing what each sanitizer can and cannot see.

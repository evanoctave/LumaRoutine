---
id: dbg-023-oven-cold-zones-readme
title: "The long oven that only warms its far end"
type: challenge
domain: debugging
tags: [cpp, lifetime, scheduler, heater-control, asan, gdb]
difficulty: 3
status: draft
verified: "broken tree fails and reference solution passes `make test` with g++ 13.3 and clang++ 18.1 on Linux x86-64 (scripts/verify_challenges.py); not run on macOS; the oven is a software model, no hardware"
updated: 2026-12-23
---

# The long oven that only warms its far end

## Scenario

A reflow oven's control firmware, C++20, with a PC simulator. Each heater zone is an object with
its own PI loop, run every 100 ms by a small cooperative scheduler (`src/scheduler.cpp`). A
`HeaterBank` holds the zones.

The ticket from production engineering:

> The first XL unit (six zones) does not come up to temperature. Zones 1 to 4 stay at room
> temperature, zones 5 and 6 regulate perfectly. No fault is latched, nothing is logged. We
> swapped the SSR board and the thermocouples; no change. The four-zone ovens running the same
> build are fine, and the XL reproduces it in the simulator, so it is not wiring.
>
> One of us added a print of each zone's duty and it says 0 % for the cold zones, as if their
> loops never ran. The scheduler reports six tasks registered. We cannot make sense of that.

## What you observe

```console
$ make run
./build/oven_sim 6
6-zone oven, warm-up from 25 C
...
zone        setpoint   actual   duty   control steps
preheat-1     150.0 C   25.0 C     0%        0   COLD
preheat-2     150.0 C   25.0 C     0%        0   COLD
soak-1        180.0 C   25.0 C     0%        0   COLD
soak-2        180.0 C   25.0 C     0%        0   COLD
reflow-1      245.0 C  245.0 C    44%     1800   ok
reflow-2      245.0 C  245.0 C    44%     1800   ok
oven NOT ready
make: *** [Makefile:36: run] Error 1

$ make run4
...
oven ready
```

`make test` builds the tests with AddressSanitizer and UndefinedBehaviorSanitizer and currently
stops with a sanitizer report.

## Your task

Find out why zones that are registered and configured never regulate, and fix it so that a bank
works with any number of zones, added at any time.

## Rules

* You may edit `src/zone.cpp`, `src/heater_bank.cpp`, `src/scheduler.cpp` and the headers in
  `include/`.
* Do not edit `tests/`, `src/oven_sim.cpp` or the `Makefile`.
* The public behaviour of `HeaterBank`, `Zone`'s accessors, `TempSensor` and `Scheduler` must
  stay as documented; the tests use it. A bank has no maximum size.

## How to run

```bash
make run     # the six-zone oven of the report
make run4    # the four-zone oven
make test    # exit status 0 only when the defect is fixed
make clean
```

For debugger work build without optimisation: `make clean && make CXXFLAGS="-O0 -g"`.

## What you will practise

* Reading a sanitizer report's three stacks as one story.
* Following a callback back to the data it captured.
* Reasoning about object identity and lifetime in C++.

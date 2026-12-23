---
id: dbg-005-greenhouse-silent-until-0250-readme
title: "The greenhouse controller that dies at ten to three"
type: challenge
domain: debugging
tags: [segfault, gdb, watchpoint, function-pointers, config-parser, embedded]
difficulty: 5
updated: 2026-12-23
---

# The greenhouse controller that dies at ten to three

## Scenario

A small controller keeps a greenhouse warm: it reads two temperature sensors, switches
heaters through relays and sounds a siren when something gets too cold. What it does is
described by a plan file (`include/plan.h` documents the format). `greenctl` is the PC build,
fed with a recorded sensor trace.

The grower's note, Friday 18 December:

> It ran all November. Last week I tidied the plan file so the alarm settings sit together on
> each line, and raised the propagator's alarm threshold. Last night the controller died at ten
> to three and the seedlings got cold. It had been running correctly since six in the evening.
> I have stared at the plan file and I cannot see a typo. It loads without any complaint.
> `data/plan.conf` is what was running, `data/plan-november.conf` is the old one, and the
> sensor log of the night is `data/night-2026-12-18.csv`.

## What you observe

```console
$ make run-ok
...
02:50 bench 4.9  prop 13.9
    SIREN  pin 12  siren        SOUNDING
03:00 bench 4.6  prop 12.5
trace finished

$ make run
build/greenctl data/plan.conf data/night-2026-12-18.csv
3 rules loaded
18:00 bench 12.3  prop 19.5
...
02:50 bench 4.9  prop 13.9
make: *** [Makefile:41: run] Segmentation fault
```

`make test` fails three of its four cases.

## Your task

1. Find the instruction that corrupted memory, not only the one that crashed. Show it
   happening.
2. Fix the defect so the controller does what `include/plan.h` promises.
3. `make test` must pass and `make run` must finish the night.
4. Answer: did November's plan work correctly? How do you know?

## Rules

- You may edit the files under `src/`.
- Do not edit `tests/`, `include/`, the `Makefile` or the files in `data/`.
- Changing the plan file is not a fix.

## How to run

```console
$ make
$ make run
$ make run-ok
$ make test
$ gdb --args build/greenctl data/plan.conf data/night-2026-12-18.csv
```

Needs a C11 compiler, make and gdb (lldb on macOS; its `watchpoint set expression` does the
same job). Linux and macOS, gcc or clang.

## What you will practise

- Separating the place where a program crashes from the place where it was damaged.
- Hardware watchpoints: stopping the program at the write that does the damage.
- Reading a corrupted pointer as data and recognising what was written into it.
- Seeing what the compiler stops checking when a parameter is `void *`.

---
id: dbg-021-logger-midnight-purge-readme
title: "The logger that dies during the midnight purge"
type: challenge
domain: debugging
tags: [c, heap, linked-list, data-logger, gdb, asan]
difficulty: 1
status: draft
verified: "broken tree fails and reference solution passes `make test` with gcc 13.3 and clang 18.1 on Linux x86-64 (scripts/verify_challenges.py); `make SAN=1 test` checked the same way; not run on macOS"
updated: 2026-12-23
---

# The logger that dies during the midnight purge

## Scenario

You have inherited the firmware of a small field data logger. It records sensor samples into
numbered *segment* files on an SD card and keeps a RAM index of those segments in
`src/segstore.c` (time span, size, an optional label, a "pinned" flag). Every night at 00:00
the housekeeping task applies the retention rule "delete everything older than 48 hours unless
it is pinned".

The hand-over note from the previous maintainer:

> Index code has been in the product for over a year without a single complaint and it passes
> the PC simulator run every night. Since we moved to the rev-C board (new SDK, new C library)
> three field units have reset at 00:00:01, always on the third night after power-up, never
> earlier. Watchdog log says the housekeeping task was running. I could not reproduce it on the
> simulator. I rebuilt the simulator against the debug heap we use for unit tests (`kit/mem.c`)
> and now the bench replay dies too, every time, so at least it is reproducible. Quota-based
> cleanup (`segstore_enforce_quota`) has never shown the problem. Out of time, sorry.

The bench replay is `src/logdemo.c`: it builds the index of a unit that has been logging for
four days and then runs the nightly retention pass.

## What you observe

```console
$ make run
./build/logdemo
before housekeeping: 12 segments, 2226000 bytes
  seg 100  age  88 h   180000 B         boot
  seg 101  age  80 h   181000 B         -
  seg 102  age  72 h   182000 B         -
  seg 103  age  64 h   183000 B  pinned alarm
  seg 104  age  56 h   184000 B         -
  seg 105  age  48 h   185000 B         -
  seg 106  age  40 h   186000 B         -
  seg 107  age  32 h   187000 B         boot
  seg 108  age  24 h   188000 B         -
  seg 109  age  16 h   189000 B         -
  seg 110  age   8 h   190000 B         -
  seg 111  age   0 h   191000 B         -

mem: access to FREED block #2 (48 bytes) at offset 40, address 0x7fbb01547ff8
make: *** [Makefile:37: run] Segmentation fault
```

(The address changes from run to run; the block number and the offset do not.)

```console
$ make test
...
[ RUN  ] test_purge_empty_index
[  OK  ] test_purge_empty_index
[ RUN  ] test_purge_oldest_only

mem: access to FREED block #18 (48 bytes) at offset 40, address 0x7fb7cb695ff8
make: *** [Makefile:40: test] Segmentation fault
```

The expected end of the replay is a line `retention: removed 5 segments older than 48 h`, the
seven remaining segments, and `heap blocks still allocated: 0`.

## Your task

1. Find out why the replay dies and why it only started to matter on the new board.
2. Fix the defect in the index code so that `make test` passes.
3. Before you look at the solution, write down in two sentences what the rule is that the
   code broke. You will meet this rule again in every language that has manual memory
   management.

## Rules

* You may edit `src/segstore.c` (and `src/logdemo.c` if you want to experiment).
* Do not edit `tests/`, `kit/`, `include/segstore.h` or the `Makefile`. The API and its
  documented behaviour stay as they are.
* "Never free anything" is not a fix: the tests count live heap blocks.

## How to run

```console
$ make            # build everything (C11, -Wall -Wextra -Wpedantic -Werror)
$ make run        # the bench replay
$ make test       # the test suite; exit status 0 only when the defect is fixed
$ make SAN=1 test # same suite with AddressSanitizer + UBSan on the C library heap
$ make clean
```

Needs a C compiler and `make`; works with gcc and clang. `kit/mem.h` explains the debug heap
(one page per block, freed blocks become inaccessible, block numbers are stable between runs,
`mem_watch_serial` lets a debugger stop when a given block is allocated or freed).

## What you will practise

* Reading a "freed block" report and turning it into a source line with `gdb`.
* Getting the three stacks that matter for any lifetime bug: who used it, who freed it, who
  allocated it (AddressSanitizer prints all three).
* Explaining why a memory bug can be invisible for a year and then appear with a new
  toolchain.

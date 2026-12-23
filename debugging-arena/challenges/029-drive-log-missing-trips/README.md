---
id: dbg-029-drive-log-missing-trips
title: "The black box that loses a trip now and then"
type: challenge
domain: debugging
tags: [c, pthreads, c11-atomics, ring-buffer, motor-controller, tsan]
difficulty: 4
updated: 2026-12-23
---

# The black box that loses a trip now and then

## Scenario

The controller of a conveyor drive keeps a black-box log: the speed loop records one sample per
period, every fault that is set or cleared gets a record, and a logger thread drains both to
storage (`src/recorder.c`, `src/evring.c`). A supervisor thread watches motor temperature and
the fieldbus heartbeat (`src/drive.c`, `src/faults.c`).

Service note:

> Twice now a customer's drive has stopped on a fault and the black box had no record of that
> fault being set. The dropped-record counter was zero for that minute. We have also seen, once
> each, a record with a bad checksum and a sample that appeared out of order. The logging ring
> is lock-free and was taken from the previous product, where it ran for three years without a
> complaint; it has been code-reviewed twice and its memory ordering is correct. The fault
> table has a mutex. The storage team suspects the flash driver.

## What you observe

```console
$ make run
build/drivesim
produced 205914 records (5914 fault changes)
logged 205810, dropped because full 98, unaccounted for 6
damaged 0, repeated or out of order 0
BLACK BOX IS NOT TRUSTWORTHY
```

The numbers change from run to run, and a run can also report damaged or repeated records
(sometimes in enormous numbers). `make test` fails, not always at the same check, for example:

```console
$ make test
test_single_thread
test_control_and_supervisor
  FAIL: damaged record delivered, number (568)
```

## Your task

1. Find the defect. Explain which interleaving loses a record without counting it, and which
   one produces a damaged record.
2. Fix it. The control loop must still never wait for storage: a full ring drops and counts.
3. `make test` must exit with status 0.

## Rules

* You may edit the files in `src/` except `main.c`, and `include/evring.h`, `include/recorder.h`,
  `include/faults.h`. Keep the functions that `tests/test_recorder.c` calls.
* Do not edit `tests/`, `src/main.c` or the `Makefile`.

## How to run

```bash
make            # build build/drivesim
make run        # three threads, then an audit of the log
make test       # recorder test, plus a ThreadSanitizer pass when the compiler has one
make clean
```

Needs a C11 compiler with POSIX threads and atomics (gcc or clang, Linux or macOS) and `make`.

## What you will practise

* Checking the assumptions a correct component makes against how the program really uses it.
* Following a call chain through a callback to find out which threads reach a function.
* Using `gdb` backtraces and ThreadSanitizer reports on concurrent code.

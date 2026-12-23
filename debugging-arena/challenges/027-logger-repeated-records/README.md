---
id: dbg-027-logger-repeated-records
title: "The log with records nobody sampled"
type: challenge
domain: debugging
tags: [c, pthreads, data-logger, queue, gdb]
difficulty: 2
updated: 2026-12-23
---

# The log with records nobody sampled

## Scenario

`dlog` is the logging pipeline of an environmental test chamber. The sampling code submits
small blocks of temperature readings (`src/logpipe.c`), a bounded queue holds them
(`src/blockq.c`) and four writer threads store them. Hand-over note from the previous owner:

> Since the last maintenance release the log sometimes contains rows with sequence number 0
> and no samples, and some rows show up twice. The "stats" command once reported a queue
> depth of 18446744073709551615 and the process pegged a CPU until we killed it. That release
> did two things: it added the "writer idle time" statistic, and it changed how writers are
> woken, to fix a hang at shutdown. We have not managed to decide which of the two, if either,
> is involved. The sampling side only has one thread. Every access to the queue is inside the
> mutex; I checked each one.

## What you observe

```console
$ make run
build/dlog
  record seq=0 count=0  <- never sampled
  record seq=0 count=0  <- never sampled
  record seq=0 count=0  <- never sampled
  record seq=1  <- already in the log
  record seq=1  <- already in the log
  record seq=1  <- already in the log
submitted 1, written 306095, repeated 38261, never sampled 267833, queue depth 18446744073709245522
queue state is impossible, giving up
```

(The counts differ from run to run.) `make test` fails in its first case:

```console
$ make test
test_one_block_while_all_writers_idle
  FAIL: sink received a block that was never submitted, seq (0)
```

## Your task

1. Explain how `count` in the queue can become a number like that when every access is locked.
2. Fix it so that every submitted block is written exactly once, also under a steady stream.
3. `make test` must exit with status 0.

## Rules

* You may edit `src/blockq.c`, `src/logpipe.c` and the headers in `include/`.
* Do not edit `tests/`, `src/main.c` or the `Makefile`. Keep the public functions.
* The shutdown behaviour must keep working: `lp_close` drains the queue and returns.

## How to run

```bash
make            # build build/dlog
make run        # replay a session and audit the output
make test       # exactly-once delivery checks
make clean
```

`make SAN=1` and `make TSAN=1` give sanitizer builds. Needs a C11 compiler with POSIX threads
(gcc or clang, Linux or macOS) and `make`.

## What you will practise

* Stopping a multithreaded program at the moment an invariant breaks, with a conditional breakpoint.
* Distinguishing a data race from a logic error between threads that lock correctly.
* The exact contract of condition variables.

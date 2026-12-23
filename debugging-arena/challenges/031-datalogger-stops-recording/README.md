---
id: dbg-031-datalogger-stops-recording-readme
title: "The data logger that stops recording"
type: challenge
domain: debugging
tags: [c, pthreads, data-logger, hang, gdb]
difficulty: 1
updated: 2026-12-23
---

# The data logger that stops recording

## Scenario

GH-Log is the data logger of a small research greenhouse. It runs on a Linux single-board
computer. Three sampler threads (air temperature, humidity, soil moisture) hand their
readings to a shared *record log* (`src/reclog.c`), which packs them into 256-byte blocks
and writes each full block to the SD card. The main thread prints a status line four times
a second.

Bug report from the grower who operates it (ticket GH-212):

> Two units stopped logging last week, one after nine days and one after eleven hours. The
> box is not dead: I can still log in, `ps` shows the process, CPU load is 0 %. But the
> status display is frozen and the file on the card stops growing. Only a restart brings
> it back, and then it is fine again for days. Both times the last lines on the console
> were a "card busy" message from the storage layer and a "record refused" from one of
> the samplers. We have seen "card busy" before without any trouble (so we thought) - the
> card vendor says it is normal while the card does housekeeping and that a retry works.

Note from the developer who looked at it first:

> I cannot reproduce it with the real card on my desk. I added a knob to the storage
> simulation instead: `logger N` makes the N-th block write report "card busy" once. With
> that the freeze happens every single time, so at least we have a test bed. I did not get
> further than that.

## What you observe

```console
$ make run
build/runlimit 6 build/logger
logger: 3 samplers, one record each per 2 ms, status every 250 ms
[ 250 ms] records=354   blocks=22   dropped=0
[ 500 ms] records=711   blocks=44   dropped=0
storage: write of block 60 failed (card busy) - block kept for retry
sampler humidity: record 320 refused (storage error)

[runlimit] 'build/logger' is still running after 6 s and was killed.
make: *** [Makefile:44: run] Error 124
```

The logger is supposed to run for three seconds, print twelve status lines and finish with
`logger: stopped cleanly - ...`. Instead nothing is printed after the storage error. (The
record counts and the name of the sampler in the last line vary from run to run.)
`runlimit` is only there so that `make run` gives your terminal back; start `build/logger`
directly when you want the process to stay around for inspection.

With the storage error switched off the logger is healthy:

```console
$ build/logger 0 | tail -n 2
[3000 ms] records=4229  blocks=264  dropped=0
logger: stopped cleanly - 4229 records accepted, 4229 written in 265 blocks, 0 dropped
```

And the tests:

```console
$ make test
build/test_reclog
[ RUN  ] records come back out of the sink unchanged
[ DONE ] records come back out of the sink unchanged
[ RUN  ] the log keeps working after the sink refused one block
  FAIL: a reclog_append() issued after a refused record has not returned
        after 2 s. The log is stuck; nothing more can be recorded.

FAILED: the log stops working after a storage error
make: *** [Makefile:47: test] Error 1
```

## Your task

1. Find out **why** the whole logger stops. "It hangs" is the symptom; you are looking for
   the exact line and the exact reason, and you should be able to say which thread is
   responsible for the other three being stuck.
2. Fix it so that a transient storage error costs at most the records that arrive while the
   card is busy, as `include/reclog.h` promises.
3. `make test` must pass.

## Rules

* Edit only `src/reclog.c`.
* Do not edit the tests, the Makefile, the headers, the storage simulation or `src/main.c`.
* Do not open `solution/` until you have a fix that passes, or you have honestly used all
  the hints.

## How to run

```bash
make            # build everything into build/
make run        # the field symptom (the logger is killed after 6 s if it never exits)
make test       # exit status 0 only when the defect is fixed
build/logger &  # leave it running, then inspect it:  gdb -p <pid>
make clean
```

Needs a C11 compiler (`cc`), `make` and POSIX threads. `gdb` (Linux) or `lldb` (macOS) is
what you will want for the investigation.

## What you will practise

* Looking at a process that is alive but does nothing: one stack trace per thread instead of
  guessing.
* Reading a `pthread_mutex_t` in the debugger to learn who holds it.
* Auditing every way out of a function, not only the one at the bottom.

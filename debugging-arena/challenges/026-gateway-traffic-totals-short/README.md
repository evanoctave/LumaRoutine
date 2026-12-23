---
id: dbg-026-gateway-traffic-totals-short
title: "The gateway that under-counts its own traffic"
type: challenge
domain: debugging
tags: [c, pthreads, telemetry, gateway, counters, tsan]
difficulty: 1
updated: 2026-12-23
---

# The gateway that under-counts its own traffic

## Scenario

`tgw` is a telemetry gateway: field nodes send small checksummed frames over several radio
links, receive workers decode them (`src/gw_frame.c`, `src/gw_ingest.c`) and a statistics
module keeps per-link traffic counters (`src/gw_stats.c`). The management shell prints the
counters with `stats show`, and since this quarter the monthly bill of each customer is
computed from the `bytes` column.

Ticket from the operations team:

> The customer on link 2 runs their own counter on the sending side and their numbers are
> consistently a few percent **higher** than ours. We blamed radio loss at first, but frames
> lost on the air never reach the gateway at all, and the customer counts acknowledged frames
> only. I then replayed traffic on the bench with `gwsim`, where nothing can get lost: the
> gateway still reports fewer frames than the generator produced, and by a different amount
> every time. `gwsim 1` (a single receive worker) is always exact. The bad-checksum column
> is usually right, sometimes a little short as well.
>
> The gateway never crashes and never logs an error. The decoder has a unit test with the
> CRC reference value and it passes. The counters were exact in release 2.2; 2.3 raised the
> number of receive workers from 1 to 4 because one core could no longer keep up, and
> switched the build from `-O0` to `-O2`. Somebody suggested the optimiser is "removing
> increments"; building with `-O0` makes the numbers different but not right.

## What you observe

```console
$ make run
build/gwsim 4 500000
gwsim: 4 worker(s), 500000 frame(s) each

link     frames       bytes  crc_err  min  max
   0     415592     8744488    62500    8   32
   1     426215     8740540    62500    8   32
   2     418836     8660036    62500    8   32
   3     434415     8706256    62500    8   32
unparseable input: 0

                 generator      gateway   difference
good frames        1750000      1695058       -54942
payload bytes     35000000     34851320      -148680
bad checksum        250000       250000            0

COUNTERS DO NOT MATCH THE GENERATOR
make: *** [Makefile:46: run] Error 1
```

The differences change from run to run (three consecutive runs on the same machine lost
101443, 63416 and 59582 good frames). With one worker the totals are exact:

```console
$ build/gwsim 1 500000
...
                 generator      gateway   difference
good frames         437500       437500            0
payload bytes      8750000      8750000            0
bad checksum         62500        62500            0

counters match the generator
```

`make test` fails in the load checks:

```console
$ make test
...
test_counters_single_thread
test_load_direct: 4 workers x 2000000 frames
  FAIL tests/test_stats.c:212: s.frames = 1442240, expected 4000000 (difference -2557760)
  FAIL tests/test_stats.c:213: s.bytes = 33349937, expected 64000000 (difference -30650063)
...
```

(Your numbers will differ; the direction of the error will not.)

## Your task

1. Find out why the gateway's counters fall behind the traffic it really processed. Be able to
   explain the mechanism down to the machine instructions involved, and why one worker is
   always exact.
2. Fix it so that the counters are exact for any number of receive workers.
3. `make test` must exit with status 0.

## Rules

* You may edit `src/gw_stats.c`, `src/gw_ingest.c`, `src/gw_frame.c` and `include/gw_stats.h`.
  The public functions must keep their names, parameters and meaning.
* Do not edit `tests/test_stats.c`, `src/gw_sim.c`, the other headers or the `Makefile`.
* Reducing the number of workers is not a fix: the gateway needs four.
* Try on your own first. `hints.md` is graduated; `solution/` is for afterwards.

## How to run

```bash
make            # build build/gwsim
make run        # 4 workers x 500000 frames; prints generator totals next to the gateway's
make test       # functional checks + load check (+ a sanitizer pass when the compiler has one)
make clean
build/gwsim 1 500000     # choose the number of workers and frames yourself
```

`make SAN=1` builds with AddressSanitizer and UBSan, `make TSAN=1` with ThreadSanitizer
(for example `make clean && make TSAN=1 && build/gwsim 2 2000`). Needs a C11 compiler with
POSIX threads (gcc or clang, Linux or macOS) and `make`.

## What you will practise

* Turning "the numbers are a bit off" into a reproducible, quantified failure.
* Reasoning about what `x++` is at the instruction level and what "atomic" really means.
* Reading a ThreadSanitizer report.
* Choosing between a mutex and atomic operations for shared counters.

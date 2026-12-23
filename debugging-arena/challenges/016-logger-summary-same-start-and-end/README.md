---
id: dbg-016-logger-summary-same-start-and-end-readme
title: "The session summary where every run ends when it starts"
type: challenge
domain: debugging
tags: [c, data-logger, cli, formatting, gdb]
difficulty: 1
updated: 2026-12-23
---

# The session summary where every run ends when it starts

## Scenario

`dlreport` is a small host-side tool that belongs to the DL-4 temperature data logger. The
logger writes a text log to its SD card (one line per sample, `S,<name>` markers between test
sessions); `dlreport` reads a log and prints one summary line per session. The lab technicians
paste that table into their test reports.

Hand-over note from the previous maintainer:

> Until 2.2 the summary showed only the start time and the span of each session. Ticket #88
> asked for an **end** column so nobody has to add times in their head. I added it in 2.3 — it
> is a one-line change in `src/report.c`, the formatter was already there. Two weeks later
> QA sent the report back: start and end are always identical. The span, the sample count and
> the temperatures are right, so the parser is fine and the data is fine. I looked at
> `report_session_line()` three times and I do not see it: the two arguments are obviously
> different. A colleague who builds with clang on his Mac says he *also* gets two identical
> columns, but "the other way round". I am out of time on this one.

## What you observe

```console
$ make run
build/dlreport data/bench_0412.log
session          start     end       span       samples       min       max      mean
warmup           08:02:11  08:02:11  000:09:50       60     21.40     38.39     33.03
soak-60          08:15:02  08:15:02  000:32:20       98     38.90     61.02     57.51
ramp-down        09:01:30  09:01:30  000:14:05      170     24.80     60.70     34.93
overnight        17:45:00  17:45:00  014:11:40      512     19.46     23.20     20.15
4 session(s), 1 line(s) skipped
```

(Output of the gcc 13 build on Linux x86-64. With clang 18 on the same machine both columns
show the *end* time instead, e.g. `warmup  08:12:01  08:12:01`.)

The first session really runs from 08:02:11 to 08:12:01 — check `data/bench_0412.log`:

```console
$ grep -n -A1 '^S,warmup' data/bench_0412.log
3:S,warmup
4-D,1775980931,2140
```

`1775980931 mod 86400 = 28931 s = 08:02:11`, and the last `D` record before `S,soak-60` is
`1775981521` = 08:12:01.

```console
$ make test
...
  FAIL tests/test_report.c:57: end column: expected "08:47:40", got "08:15:02"
         line: soak-60          08:15:02  08:15:02  000:32:38        3     24.81     61.07     48.59
...
45 checks, 5 failed
make: *** [Makefile:36: test] Error 1
```

## Your task

1. Explain **why** the two columns are identical although the two arguments are different, and
   why gcc and clang disagree about which value wins. "I changed something and it went away"
   does not count: write the mechanism down in two or three sentences before you fix anything.
2. Fix the defect so that `make test` exits with status 0.
3. Decide whether the same defect can bite anywhere else in this code base, and say why or
   why not.

## Rules

* You may edit: `src/timefmt.c`, `src/report.c`, `include/timefmt.h`.
* Do not edit `tests/`, `Makefile`, `src/session.c`, `src/main.c`, `include/session.h`,
  `include/report.h` or the data file. The tests use only the functions declared in
  `session.h` and `report.h`; the output format documented in `report.h` is the contract.
* Function signatures in `timefmt.h` are yours to change.
* No new warnings: the build uses `-std=c11 -Wall -Wextra -Wpedantic -Werror`.
* Work without `hints.md` for at least 10 minutes; open `solution/` only when you are done.

## How to run

```bash
make            # build build/dlreport
make run        # reproduce the symptom on data/bench_0412.log
make test       # unit tests; exit status 0 only when the defect is fixed
make SAN=1 test # same with AddressSanitizer + UBSan (try it: what does it tell you here?)
make CC=clang run
make clean
```

Requires a C11 compiler and make. Linux and macOS.

## What you will practise

* Reading a symptom precisely: which columns are wrong, which are right, and what that rules out.
* Using `gdb` (`break`, `finish`, `print`, `info symbol`) to look at what a function *returns*
  rather than what you assume it returns.
* The C rules for storage duration and for the order in which function arguments are evaluated.
* Judging an API by what it forces its callers to know.

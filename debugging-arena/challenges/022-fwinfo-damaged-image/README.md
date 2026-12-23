---
id: dbg-022-fwinfo-damaged-image-readme
title: "The image inspector that aborts on a damaged file"
type: challenge
domain: debugging
tags: [c, heap, error-handling, cleanup, firmware-image, gdb, asan]
difficulty: 2
status: draft
verified: "broken tree fails and reference solution passes `make test` with gcc 13.3 and clang 18.1 on Linux x86-64 (scripts/verify_challenges.py); `make SAN=1 test` checked the same way; not run on macOS"
updated: 2026-12-23
---

# The image inspector that aborts on a damaged file

## Scenario

`fwinfo` is a small host tool in a bootloader project. The build server packs each firmware
release into an "FWPK" package (header, segment table, payloads, CRC-32 everywhere); the
flashing station on the production line runs `fwinfo` on the downloaded package before it
programs a board. The station's wrapper script acts on the exit status:

| exit status | meaning | what the station does |
|---|---|---|
| 0 | package is valid | program the board |
| 3 | package is damaged | download it again, retry |
| anything else | the tool itself is broken | stop the line, page an engineer |

Ticket from the line, lightly edited:

> Twice this month the station stopped the line at shift start with "fwinfo failed
> (status 134)". Both times the package on the station turned out to be damaged (Wi-Fi
> dropped during the nightly sync). A damaged package is supposed to give status 3 and a
> retry, and usually it does - we get truncated downloads every other week and those have
> always been handled. I kept one of the bad files; it is the same size as the good one.
> `cmp` says they differ in exactly one byte.
>
> Tried: rebuilt fwinfo from a clean checkout (same result), ran the good package 1000 times
> in a loop (never fails), ran it under the project's debug heap (see below - it complains,
> but I do not know the reader code well enough to say who is wrong).

`make run` regenerates the three situations: a good package, a truncated one and one with a
single inverted bit.

## What you observe

```console
$ make run
$ ./build/fwinfo build/samples/good.img
build/samples/good.img: firmware 2.4.3, entry 0x08004000, 3 segments, 10232 payload bytes
  [0] .vectors load 0x08004000     392 bytes  crc 0x61d2d43c
  [1] .text    load 0x08004188    9200 bytes  crc 0xaf757e0d
  [2] .data    load 0x08006578     640 bytes  crc 0x4171c06d
(exit status 0)
$ ./build/fwinfo build/samples/truncated.img
fwinfo: build/samples/truncated.img: file is truncated
(exit status 3)
$ ./build/fwinfo build/samples/bitflip.img

mem: DOUBLE FREE of block #5 (9200 bytes), address 0x7f0b3ccdac10
Aborted
(exit status 134)
```

Expected for the third file: one line on stderr naming the damaged segment, and exit
status 3.

```console
$ make test
...
[ RUN  ] test_overlapping_segments
[  OK  ] test_overlapping_segments
[ RUN  ] test_payload_damage_first_segment

mem: DOUBLE FREE of block #26 (64 bytes), address 0x7f434f964fc0
make: *** [Makefile:54: test] Aborted
```

(Addresses differ from run to run; block numbers do not.)

## Your task

1. Find the two places that release the same block, and decide which of them is wrong.
   "Both look reasonable" is the normal state of this kind of bug; the question to answer is
   *who owns the block at that point?*
2. Fix the reader so that every damaged package is rejected with the documented status and
   nothing is leaked or released twice. `make test` must pass.
3. Explain why truncated files never triggered the problem.

## Rules

* You may edit `src/fwimage.c` and `src/fwinfo.c`.
* Do not edit `tests/`, `kit/`, the headers in `include/` or the `Makefile`. The file format
  and the API contract in `include/fwimage.h` are fixed.
* The tests count live heap blocks after every rejected package, so removing cleanup code
  until the abort disappears will not pass.

## How to run

```console
$ make            # build fwinfo, the tests and the sample packages (C11, -Wall -Wextra -Wpedantic -Werror)
$ make run        # the three sample packages, with exit statuses
$ make test       # the test suite; exit status 0 only when the defect is fixed
$ make SAN=1 test # same suite with AddressSanitizer + UBSan on the C library heap
$ make clean
```

Needs a C compiler and `make`; works with gcc and clang. `kit/mem.h` documents the debug
heap, including `mem_watch_serial` for stopping in a debugger when one particular block is
allocated or freed.

## What you will practise

* Following one heap block through its whole life (allocate, first free, second free) with
  breakpoints instead of guessing.
* Reading `goto fail` cleanup code and stating the ownership rule it relies on.
* Testing error paths systematically (every length, every bit) instead of the two samples
  somebody happened to have.

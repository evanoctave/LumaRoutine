---
id: dbg-010-meter-room-gateway-memory-readme
title: "The poller that only grows in one building"
type: challenge
domain: debugging
tags: [memory-leak, cpp, callbacks, timers, rs485, modbus, gdb]
difficulty: 5
status: draft
verified: "broken tree: make test fails, make run shows growth from minute 4; with solution/ applied make test passes (g++ 13.3 and clang++ 18.1, and SAN=1, Linux x86-64). Simulated bus only, no meters or RS-485 hardware involved; not run on macOS."
updated: 2026-12-23
---

# The poller that only grows in one building

## Scenario

A gateway in each building's meter room reads energy meters over RS-485 and forwards the
values. You maintain its C++ poller: it sends a read request, waits for the reply, retries on
timeout or checksum error, and drops a read that is no longer wanted. The contract is at the
top of `include/poller.hpp`.

Ticket history:

> **Building C** gateway reboots on out-of-memory every few days. A, B and D run the same image
> and are flat for months.
> Note from the electrician: the run to meter 4 in C goes past the lift motor, we see
> communication errors on it now and then. Cable replacement is scheduled for spring.
> Note from a colleague: I unplugged a meter on the bench, polled once a second for a whole
> weekend under valgrind. Every read failed after three tries, and valgrind was clean. So the
> timeout path does not leak. I think it is fragmentation.

## What you observe

`make run` simulates eight minutes. Each of four meters is polled four times a second; the
line to meter 4 goes bad after the third minute.

```
$ make run
minute  meter-4    values  failed  superseded  live-blocks  live-bytes
     1  good          960       0           0            4         192
     2  good         1920       0           0            4         192
     3  good         2880       0           0            4         192
     4  bad          3600       0         239          968       49352
     5  bad          4320       0         479         1928       98312
     6  bad          5040       0         719         2888      147272
     7  bad          5760       0         959         3848      196232
     8  bad          6480       0        1199         4808      245192
```

`make test` ends with a failure count and exit status 2.

## Your task

Find what keeps the memory alive and repair the poller so that `make test` exits 0. Explain to
yourself why the colleague's weekend test could not see it.

## Rules

- You may edit the files in `src/` and `include/poller.hpp`.
- Do not edit `tests/`, `kit/`, `tools/`, the other headers or the `Makefile`.
- The public interface and the contract of `Poller` stay as they are.
- No help from an AI. `hints.md` exists; open one hint at a time.
- `solution/` is for afterwards.

## How to run

```
make                          # build into build/
make run                      # the site simulation
make test                     # exit status 0 only when the defect is fixed
make clean
make clean && make SAN=1 test # AddressSanitizer + UBSan build
```

Host only (Linux or macOS, `g++` or `clang++`, C++20). `kit/alloc_count.hpp` replaces the
global `operator new`/`delete` with counting versions; read it first. It can list the live
blocks and stop in a debugger when a particular one is allocated.

## What you will practise

- Finding out what keeps a C++ object alive when a leak report only says where it was made.
- Reading `std::shared_ptr` reference counts and searching the heap for a pointer in gdb.
- Following the lifetime of closures handed to timers and I/O layers.
- Checking every way an operation can end, not only the ways it usually ends.

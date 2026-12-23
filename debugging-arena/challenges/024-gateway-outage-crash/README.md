---
id: dbg-024-gateway-outage-crash-readme
title: "The gateway that crashes a while after the link drops"
type: challenge
domain: debugging
tags: [c, heap, telemetry, gateway, queues, gdb, asan]
difficulty: 4
status: draft
verified: "broken tree fails and reference solution passes `make test` with gcc 13.3 and clang 18.1 on Linux x86-64 (scripts/verify_challenges.py); not run on macOS; the radio link is simulated"
updated: 2026-12-23
---

# The gateway that crashes a while after the link drops

## Scenario

A telemetry gateway collects readings from field nodes. Every message is shared by up to three
consumers: the cellular **uplink** (one message in flight, retried until acknowledged), the local
**historian** (writes to disk in batches) and, for alarms, the **alarm panel**.

Operations wrote:

> Site 7 gateway restarted 11 times this month, always with SIGSEGV in the historian writer. The
> historian code is twenty lines and has not changed since spring. Every restart is during a
> cellular outage, though not every outage causes one; blips of a few seconds are harmless. The
> modem vendor says it is not them. The bench simulation with a 90 s outage dies the same way.

## What you observe

```console
$ make run
./build/gwsim
t= 30 s  historian flush: 61 records pending
         written: 61 total, last #61 | uplink delivered 60, pending 1, dropped 0, timeouts 0
t= 40 s  cellular link lost
t= 60 s  historian flush: 60 records pending

mem: access to FREED block #82 (25 bytes) at offset 15, address 0x...
make: *** [Makefile:37: run] Segmentation fault
```

`make test` stops the same way in the third test.

## Your task

Find out who releases memory that the historian still needs, and fix it. No record may be lost
or duplicated, nothing may leak, and the counters promised in `include/gateway.h` must hold.

## Rules

* You may edit everything in `src/` except `gwsim.c`, and `msg.h`, `msgq.h`, `uplink.h`.
* Do not edit `tests/`, `kit/`, `include/gateway.h`, `src/gwsim.c` or the `Makefile`.

## How to run

```bash
make run           # the outage simulation
make test          # exit status 0 only when the defect is fixed
make SAN=1 test    # the same tests under AddressSanitizer
make clean
```

`kit/mem.h` explains the debug heap, including `mem_watch_serial`. For debugger work use
`make clean && make CFLAGS="-O0 -g"`.

## What you will practise

* Auditing the life of one heap object across several owners.
* Conditional breakpoints with commands, to log instead of stop.
* Reading and writing ownership contracts for C APIs.
